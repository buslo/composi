#pragma once

#include "composi/reactive/slot_value.hpp"

#include <compare>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <source_location>
#include <utility>
#include <vector>

namespace composi {

class CellBase;

/// A body that runs again when a cell that it read changes. It also owns the slots of remember() and State.
class Scope {
public:
    explicit Scope(std::function<void()> body);
    ~Scope();

    Scope(Scope const &) = delete;
    Scope &operator=(Scope const &) = delete;

    /// Runs the body, records its reads, and drops each slot that the body did not reach.
    void run();

    /// The scope that runs now, or null.
    static Scope *current();

    /// Stores a function that runs once, before the next run or at destruction.
    void stash_cleanup(std::function<void()> cleanup);

    /// The scopes that compute the cells that this scope read on its last run.
    std::vector<Scope *> producers() const;

    /// Marks this scope as queued. Returns false if it was already queued.
    bool try_mark_queued() {
        return !std::exchange(queued_, true);
    }
    void clear_queued() {
        queued_ = false;
    }

    /// Enters and leaves a key() group.
    void push_group(std::size_t id_hash);
    void pop_group();

    /// Returns the slot for a call site. The slot is null on the first visit, and the caller fills it.
    std::unique_ptr<SlotValue> &remember_slot(std::source_location const &site);

private:
    friend class CellBase;

    struct CallSite {
        std::vector<std::size_t> group;
        std::uintptr_t file;
        std::uint_least32_t line;
        std::uint_least32_t column;
        auto operator<=>(CallSite const &) const = default;
    };
    struct SlotKey {
        CallSite site;
        int occurrence; // the count of earlier visits to this site in the same run
        auto operator<=>(SlotKey const &) const = default;
    };

    void run_cleanup();
    void clear_reads();
    void sweep_unvisited_slots();

    std::function<void()> body_;
    std::function<void()> cleanup_;
    bool queued_ = false;
    std::vector<CellBase *> reads_;

    std::vector<std::size_t> group_path_;
    std::map<CallSite, int> occurrences_;
    std::set<SlotKey> visited_;
    std::map<SlotKey, std::unique_ptr<SlotValue>> slots_;
};

namespace detail {

/// Sets Scope::current() for the lifetime of this object. A null scope records no read and owns no slot.
class CurrentScope {
public:
    explicit CurrentScope(Scope *scope);
    ~CurrentScope();
    CurrentScope(CurrentScope const &) = delete;
    CurrentScope &operator=(CurrentScope const &) = delete;

private:
    Scope *previous_;
};

} // namespace detail
} // namespace composi

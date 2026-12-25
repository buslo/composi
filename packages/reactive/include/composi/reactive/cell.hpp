#pragma once

#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

namespace composi {

class Scope;

/// The part of an observable cell that does not depend on the value type: its subscribers and its staged flag.
class CellBase {
public:
    CellBase() = default;
    CellBase(CellBase const &) = delete;
    CellBase &operator=(CellBase const &) = delete;
    virtual ~CellBase();

    /// Subscribes the active scope, if there is one.
    void record_read();

    /// Queues every subscribed scope.
    void invalidate();

    /// Adds this cell to the staged set.
    void mark_staged();

    /// Moves the pending value to the committed value. Returns true if the committed value changed.
    virtual bool commit_pending() {
        return false;
    }

    /// The scope that computes this cell. It is null for a State cell.
    Scope *producer() const {
        return producer_;
    }
    void set_producer(Scope *scope) {
        producer_ = scope;
    }

    /// The number of subscribed scopes. Use it in tests only.
    std::size_t subscriber_count() const {
        return subscribers_.size();
    }

private:
    friend class Scope;
    friend void commit_staged();

    std::vector<Scope *> subscribers_;
    Scope *producer_ = nullptr;
    bool staged_ = false;
};

/// A cell that holds a T. Each State<T> that points to it keeps it alive.
template <class T>
struct StateCell : CellBase {
    explicit StateCell(T v)
        : committed(std::move(v)) {}

    T committed;

    /// The pending value, or the committed value if there is no pending one.
    T const &newest() const {
        return pending_.has_value() ? *pending_ : committed;
    }

    /// Parks `value` until the next commit. A value equal to the current pending or committed value is dropped.
    void stage(T value) {
        if (newest() == value) {
            return;
        }
        pending_ = std::move(value);
        mark_staged();
    }

    bool commit_pending() override {
        if (!pending_.has_value()) {
            return false;
        }
        T next = std::move(*pending_);
        pending_.reset();
        if (committed == next) {
            return false;
        }
        committed = std::move(next);
        return true;
    }

private:
    std::optional<T> pending_;
};

} // namespace composi

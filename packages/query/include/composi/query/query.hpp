#pragma once

#include "composi/query/client.hpp"
#include "composi/query/match.hpp"
#include "composi/query/method.hpp"

#include "composi/reactive/remember.hpp"
#include "composi/reactive/scope.hpp"
#include "composi/reactive/slot_value.hpp"

#include <concepts>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <source_location>
#include <type_traits>
#include <utility>

namespace composi {

/// How a Query loads its value.
struct QueryOptions {
    /// Shows the value of the old input until the one of the new input arrives. Use it for a search, where each key is a new input.
    bool keep_previous = false;
};

namespace detail {

/// Throws std::logic_error if match() has the same case two times.
void check_new_case(bool is_new);
void log_failure(QueryEntry &entry);

/// Keeps the entry of a Query between two runs of the component.
template <class Entry>
struct QuerySlot : SlotValue {
    std::shared_ptr<QueryCore> core;
    std::shared_ptr<Entry> entry;
    std::shared_ptr<typename Entry::Shown const> previous; // the last value of another input

    void set(std::shared_ptr<QueryCore> const &next,
             typename Entry::Input const &input,
             bool keep_previous) {
        if (core == next && entry->input == input) {
            return;
        }
        previous = !keep_previous || core != next ? nullptr : entry->shown() ? entry->shown()
                                                                             : previous;
        stop();
        core = next;
        entry = next->template entry<Entry>(input);
        entry->observe();
        entry->load_if_stale(*core);
    }
    void stop() override {
        if (entry) {
            std::exchange(entry, nullptr)->release();
        }
    }
};

/// What a Query and a PagedQuery have in common.
template <class Entry>
class Reader {
public:
    using Input = typename Entry::Input;
    using Value = typename Entry::Shown;

    /// Runs the function of the current case. The order of the cases is free.
    /// A missing case draws nothing, but an error without `when::failure` writes a line to the log.
    /// After a failed reload, the case is `failure`, and value() still has the old value.
    void match(std::initializer_list<MatchCase<Value>> cases) const {
        std::function<void()> const *loading = nullptr;
        std::function<void(Value const &)> const *shown = nullptr;
        std::function<void()> const *empty = nullptr;
        std::function<void(Failure const &)> const *failed = nullptr;
        for (MatchCase<Value> const &one : cases) {
            auto const take = [](auto const &function, auto &place) {
                if (function) {
                    check_new_case(place == nullptr);
                    place = &function;
                }
            };
            take(one.loading, loading);
            take(one.value, shown);
            take(one.empty, empty);
            take(one.failure, failed);
        }

        if (std::optional<Failure> const error = failure()) {
            failed != nullptr ? (*failed)(*error) : log_failure(*entry());
        } else if (auto const now = value()) {
            if constexpr (requires { static_cast<bool>(now->empty()); }) {
                if (empty != nullptr && now->empty()) {
                    (*empty)();
                    return;
                }
            }
            if (shown != nullptr) {
                (*shown)(*now);
            }
        } else if (loading != nullptr) {
            (*loading)();
        }
    }

    /// The last value, or null. It subscribes, as `*` on a State does. The pointer keeps the value alive, so you can capture it.
    std::shared_ptr<Value const> value() const {
        *entry()->version;
        return entry()->value ? entry()->shown() : previous_;
    }

    /// The error of the last load, or nothing. A new load removes it.
    std::optional<Failure> failure() const {
        *entry()->version;
        return entry()->failure;
    }

    /// True during each load, also while an old value shows.
    bool is_loading() const {
        return *entry()->loading;
    }

    /// An action that loads the value again, also if it is fresh. The old value stays until the new one arrives.
    struct Reload {
        std::weak_ptr<QueryCore> core;
        std::shared_ptr<Entry> entry;
        void operator()() const {
            if (auto const alive = core.lock()) {
                entry->load(*alive);
            }
        }
    };
    Reload reload;

protected:
    Reader(char const *name,
           Input const &input,
           QueryOptions const &options,
           std::source_location const &site) {
        auto &slot = slot_at<QuerySlot<Entry>>(
           require_scope(name),
           site,
           [] {
               return std::make_unique<QuerySlot<Entry>>();
           });
        slot.set(
           current_query_client().core_,
           input,
           options.keep_previous);
        reload = {slot.core, slot.entry};
        previous_ = slot.previous;
    }

    std::shared_ptr<Entry> const &entry() const {
        return reload.entry;
    }

private:
    std::shared_ptr<Value const> previous_;
};

} // namespace detail

/// Reads data with one method. Declare it in a component:
///   Query<GetProfile> const profile{user_id};
///   profile.match({
///       {when::loading, [] { Spinner(); }},
///       {when::value, [](Profile const &value) { Text(value.name); }},
///       {when::failure, [=](Failure const &failure) { Text(failure.message()); Button("Try again", profile.reload); }},
///   });
/// It loads when the component appears, when the input changes, and after client.invalidate() with its key.
/// A value from the cache shows at once. If the value is fresh, there is no request. See `stale_time` in method.hpp.
/// Two components with the same method and input share one value and one request.
/// The request stops when no component needs it. A copy is cheap, so capture it with [=].
template <QueryMethod M>
class Query : public detail::Reader<detail::MethodEntry<M>> {
    using Base = detail::Reader<detail::MethodEntry<M>>;

public:
    using Input = InputOf<M>;
    using Output = OutputOf<M>;

    explicit Query(Input input,
                   std::source_location site = std::source_location::current())
        : Query(
             std::move(input),
             QueryOptions{},
             site) {}
    Query(Input input,
          QueryOptions options,
          std::source_location site = std::source_location::current())
        : Base(
             "Query",
             input,
             options,
             site) {}

    /// For a method without an input.
    explicit Query(std::source_location site = std::source_location::current())
        requires std::same_as<Input, NoInput>
        : Query(
             NoInput{},
             QueryOptions{},
             site) {}
};

} // namespace composi

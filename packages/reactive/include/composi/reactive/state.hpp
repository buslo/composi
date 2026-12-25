#pragma once

#include "composi/reactive/cell.hpp"
#include "composi/reactive/remember.hpp"
#include "composi/reactive/scope.hpp"
#include "composi/reactive/slot_value.hpp"

#include <concepts>
#include <memory>
#include <source_location>
#include <string>
#include <utility>

namespace composi {

namespace detail {

/// Returns the cell that the active scope keeps for `site`, or a new cell if no scope is active.
template <class T>
std::shared_ptr<StateCell<T>> cell_at(T initial,
                                      std::source_location const &site) {
    auto const make = [&] {
        return std::make_shared<StateCell<T>>(std::move(initial));
    };
    Scope *scope = Scope::current();
    if (scope == nullptr) {
        return make();
    }
    using Slot = Holder<std::shared_ptr<StateCell<T>>>;
    return slot_at<Slot>(
              *scope,
              site,
              [&] {
                  return std::make_unique<Slot>(make());
              })
       .value;
}

} // namespace detail

/// An observable value. `*` reads it, `=` writes it, and nothing else does:
///   State count{0};
///   count = *count + 1;
/// A component body and an effect read the committed value, so that one frame is consistent.
/// All other code, such as an event handler, reads the newest value.
///
/// In a component body, the component keeps the value: the next run gets the same value, and ignores the initial one.
/// In other places, such as a model or a global, each State is new.
/// Copies share one cell and keep it alive. Capture a State by value, because a body outlives its caller.
template <class T>
class State {
    static_assert(
       std::equality_comparable<T>,
       "State<T> requires T == T for the write equality gate");

public:
    explicit State(T initial,
                   std::source_location site = std::source_location::current())
        : cell_(detail::cell_at(
             std::move(initial),
             site)) {}

    State(State const &) = default;
    State(State &&) noexcept = default;
    State &operator=(State const &) = delete; // `=` sets the value, not the handle
    State &operator=(State &&) = delete;

    /// Returns the value, and subscribes the active scope.
    T operator*() const {
        cell_->record_read();
        return peek();
    }

    /// Returns the value, and does not subscribe.
    T peek() const {
        return Scope::current() != nullptr ? cell_->committed : cell_->newest();
    }

    /// Stages a write. The next drain() commits it and runs the scopes that read this State.
    State const &operator=(T value) const {
        cell_->stage(std::move(value));
        return *this;
    }

    StateCell<T> *cell() const {
        return cell_.get();
    }

private:
    std::shared_ptr<StateCell<T>> cell_;
};

/// `State name{"text"}` holds a std::string, because a pointer comparison does not find a change in the text.
State(char const *) -> State<std::string>;

} // namespace composi

#pragma once

#include "compose/reactive/cell.hpp"
#include "compose/reactive/remember.hpp"
#include "compose/reactive/scope.hpp"
#include "compose/reactive/slot_value.hpp"

#include <concepts>
#include <exception>
#include <memory>
#include <source_location>
#include <string>
#include <utility>

namespace compose {

namespace detail {

/// Returns the cell that the active scope keeps for `site`, or a new cell if no scope is active.
template <class T>
std::shared_ptr<StateCell<T>> cell_at(T initial, std::source_location const &site) {
  auto const make = [&] { return std::make_shared<StateCell<T>>(std::move(initial)); };
  Scope *scope = Scope::current();
  if (scope == nullptr) {
    return make();
  }
  using Slot = Holder<std::shared_ptr<StateCell<T>>>;
  return slot_at<Slot>(*scope, site, [&] { return std::make_unique<Slot>(make()); }).value;
}

/// A copy of the value of a cell, for one statement. The destructor stages the copy if the statement changed it.
template <class T>
class Edit {
public:
  explicit Edit(std::shared_ptr<StateCell<T>> cell) : cell_(std::move(cell)), before_(cell_->newest()), value_(before_) {}
  Edit(Edit const &) = delete;
  Edit &operator=(Edit const &) = delete;
  ~Edit() {
    // Compares with `before_`, not with the cell: another Edit in the same statement can already have staged a change.
    if (std::uncaught_exceptions() == exceptions_ && !(value_ == before_)) {
      cell_->stage(std::move(value_));
    }
  }

  T *operator->() { return &value_; }

private:
  std::shared_ptr<StateCell<T>> cell_;
  T before_;
  T value_;
  int exceptions_ = std::uncaught_exceptions(); // more of them in the destructor: the statement threw
};

} // namespace detail

/// An observable value:
///   State count{0};
///   *count               reads it
///   count = 5            writes it
///   count += 1           changes it
///   todos->push_back(t)  changes it through a member function
/// A component body and an effect read the committed value, so that one frame is consistent.
/// All other code, such as an event handler, reads the newest value.
///
/// In a component body, the component keeps the value: the next run gets the same value, and ignores the initial one.
/// In other places, such as a model or a global, each State is new.
/// Copies share one cell and keep it alive. Capture a State by value, because a body outlives its caller.
template <class T>
class State {
  static_assert(std::equality_comparable<T>, "State<T> requires T == T for the write equality gate");

public:
  explicit State(T initial, std::source_location site = std::source_location::current()) : cell_(detail::cell_at(std::move(initial), site)) {}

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
  T peek() const { return Scope::current() != nullptr ? cell_->committed : cell_->newest(); }

  /// Calls a member of the newest value, stages the result if it changed, and subscribes the active scope.
  /// The value is a copy that dies at the end of the statement, so do not keep an iterator or a reference from it.
  detail::Edit<T> operator->() const {
    cell_->record_read();
    return detail::Edit<T>(cell_);
  }

  /// Adds to the newest value, and does not subscribe.
  template <class U>
    requires requires(T &value, U const &other) { value += other; }
  State const &operator+=(U const &other) const {
    T value = cell_->newest();
    value += other;
    return *this = std::move(value);
  }

  template <class U>
    requires requires(T &value, U const &other) { value -= other; }
  State const &operator-=(U const &other) const {
    T value = cell_->newest();
    value -= other;
    return *this = std::move(value);
  }

  /// Stages a write. The next drain() commits it and runs the scopes that read this State.
  State const &operator=(T value) const {
    cell_->stage(std::move(value));
    return *this;
  }

  StateCell<T> *cell() const { return cell_.get(); }

private:
  std::shared_ptr<StateCell<T>> cell_;
};

/// `State name{"text"}` holds a std::string, because a pointer comparison does not find a change in the text.
State(char const *) -> State<std::string>;

} // namespace compose

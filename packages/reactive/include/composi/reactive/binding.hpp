#pragma once

#include "composi/reactive/derived.hpp"
#include "composi/reactive/state.hpp"

#include <concepts>
#include <functional>
#include <type_traits>
#include <utility>

namespace composi {

/// A parameter that accepts a constant, a State, a Derived, or a function. Each constructor is implicit by design.
template <class T>
class Binding {
public:
    Binding(T constant)
        : reactive_(false),
          read_([v = std::move(constant)] {
              return v;
          }) {}
    Binding(State<T> const &state)
        : reactive_(true),
          read_([state] {
              return *state;
          }) {}
    Binding(Derived<T> const &derived)
        : reactive_(true),
          read_([derived] {
              return *derived;
          }) {}

    template <class F>
        requires std::invocable<F const &> && std::convertible_to<std::invoke_result_t<F const &>, T> && (!std::same_as<std::decay_t<F>, Binding>)
    Binding(F fn)
        : reactive_(true),
          read_([fn = std::move(fn)]() -> T {
              return fn();
          }) {}

    /// False for a constant.
    bool reactive() const {
        return reactive_;
    }

    /// Returns the current value, and subscribes the active scope to each cell that it reads.
    T evaluate() const {
        return read_();
    }

private:
    bool reactive_;
    std::function<T()> read_;
};

} // namespace composi

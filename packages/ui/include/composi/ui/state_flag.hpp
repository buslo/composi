#pragma once

#include "composi/reactive/state.hpp"

#include <functional>
#include <optional>
#include <type_traits>
#include <utility>

namespace composi::ui {

/// A State that says yes or no for one element, or a State that holds the value of one element among several.
struct StateFlag {
    std::function<bool()> read;
    std::function<void(bool)> write;

    StateFlag(std::function<bool()> r,
              std::function<void(bool)> w)
        : read(std::move(r)),
          write(std::move(w)) {}
    StateFlag(State<bool> state)
        : read([=] {
              return *state;
          }),
          write([=](bool on) {
              state = on;
          }) {}

    template <class T>
    StateFlag(State<std::optional<T>> state,
              std::type_identity_t<T> value)
        : read([=] {
              return *state == value;
          }),
          write([=](bool on) {
              if (on) {
                  state = value;
              } else if (*state == value) { // it can hold the value of another element already
                  state = std::nullopt;
              }
          }) {}
};

} // namespace composi::ui

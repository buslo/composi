#pragma once

#include "composi/query/failure.hpp"

#include <functional>
#include <utility>

namespace composi {

/// The names of the cases for match().
namespace when {

/// The case before the first value.
struct Loading {};
/// The case with a value.
struct Value {};
/// The case with a value that has no items.
struct Empty {};
/// The case with an error.
struct Failed {};

inline constexpr Loading loading; // no value yet
inline constexpr Value value;
inline constexpr Empty empty; // a value with `empty()` that is true. Without this case, it goes to `value`
inline constexpr Failed failure;

} // namespace when

/// One case of match(): its name, and the function that draws it. The name decides what the function gets.
template <class T>
struct MatchCase {
    std::function<void()> loading;
    std::function<void(T const &)> value;
    std::function<void()> empty;
    std::function<void(Failure const &)> failure;

    MatchCase(when::Loading,
              std::function<void()> draw)
        : loading(std::move(draw)) {}
    MatchCase(when::Value,
              std::function<void(T const &)> draw)
        : value(std::move(draw)) {}
    MatchCase(when::Empty,
              std::function<void()> draw)
        requires requires(T const &all) { static_cast<bool>(all.empty()); }
        : empty(std::move(draw)) {}
    MatchCase(when::Failed,
              std::function<void(Failure const &)> draw)
        : failure(std::move(draw)) {}
};

} // namespace composi

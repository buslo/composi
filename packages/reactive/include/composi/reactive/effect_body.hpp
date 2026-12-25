#pragma once

#include "composi/reactive/scope.hpp"

#include <concepts>
#include <functional>
#include <type_traits>
#include <utility>

namespace composi {

/// A function that returns nothing, or returns a cleanup function.
template <class F>
concept EffectBody = std::invocable<F &>
                     && (std::is_void_v<std::invoke_result_t<F &>> || std::convertible_to<std::invoke_result_t<F &>, std::function<void()>>);

namespace detail {

/// Converts an effect function to a scope body. If the function returns a cleanup, the scope keeps it.
/// A plain std::function<void()> accepts such a function too, but it drops the cleanup without an error.
template <EffectBody F>
std::function<void()> make_effect_body(F f) {
    if constexpr (std::is_void_v<std::invoke_result_t<F &>>) {
        return std::function<void()>(std::move(f));
    } else {
        return [f = std::move(f)]() mutable {
            std::function<void()> cleanup = f();
            if (Scope *scope = Scope::current()) {
                scope->stash_cleanup(std::move(cleanup));
            }
        };
    }
}

} // namespace detail
} // namespace composi

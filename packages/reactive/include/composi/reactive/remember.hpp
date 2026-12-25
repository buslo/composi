#pragma once

#include "composi/reactive/scope.hpp"
#include "composi/reactive/slot_value.hpp"

#include <cstddef>
#include <functional>
#include <memory>
#include <source_location>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

namespace composi {
namespace detail {

/// Returns the active scope, or throws an error that names the caller.
inline Scope &require_scope(char const *caller) {
    if (Scope *scope = Scope::current()) {
        return *scope;
    }
    throw std::runtime_error(std::string("composi: ") + caller + "() called outside an active scope");
}

/// Returns the slot content for a call site, and calls `make` on the first visit.
/// The cast is safe, because one call site always stores the same type.
template <class Slot, class Make>
Slot &slot_at(Scope &scope,
              std::source_location const &site,
              Make &&make) {
    std::unique_ptr<SlotValue> &slot = scope.remember_slot(site);
    if (!slot) {
        slot = std::forward<Make>(make)();
    }
    return static_cast<Slot &>(*slot);
}

} // namespace detail

/// Calls `factory` on the first run of the scope, and returns the same stored value on later runs.
/// The value dies when a run of the scope does not reach this call.
/// The factory runs outside the scope, so a State that it creates belongs to the value. Use this for a model:
///   Settings &settings = remember([] { return Settings{}; });
template <class F>
auto remember(F &&factory,
              std::source_location site = std::source_location::current()) -> std::invoke_result_t<F &&> & {
    using Box = Holder<std::invoke_result_t<F &&>>;
    Scope &scope = detail::require_scope("remember");
    return detail::slot_at<Box>(
              scope,
              site,
              [&] {
                  detail::CurrentScope none(nullptr);
                  return std::make_unique<Box>(std::invoke(std::forward<F>(factory)));
              })
       .value;
}

/// Gives the slots inside `body` an identity that follows `id`. Use it in a loop.
template <class Id, class F>
void key(Id const &id,
         F &&body) {
    struct Group {
        Scope &scope;
        Group(Scope &s,
              std::size_t id_hash)
            : scope(s) {
            scope.push_group(id_hash);
        }
        ~Group() {
            scope.pop_group();
        }
    };
    Group group(detail::require_scope("key"), std::hash<Id>{}(id));
    std::forward<F>(body)();
}

} // namespace composi

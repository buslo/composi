#pragma once

#include "composi/reactive/deps.hpp"
#include "composi/reactive/effect_body.hpp"
#include "composi/reactive/remember.hpp"
#include "composi/reactive/scope.hpp"
#include "composi/reactive/slot_value.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <source_location>
#include <utility>

namespace composi {
namespace detail {

struct EffectSlot : SlotValue {
    std::optional<Scope> scope;
    Deps deps;

    void start(std::function<void()> body,
               Deps next) {
        scope.reset(); // the old cleanup runs before the new body
        deps = std::move(next);
        scope.emplace(std::move(body));
        scope->run();
    }
    void stop() override {
        scope.reset();
    }
};

template <class F>
void run_effect(F body,
                Deps deps,
                std::source_location const &site) {
    auto &slot = slot_at<EffectSlot>(
       require_scope("Effect"),
       site,
       [] {
           return std::make_unique<EffectSlot>();
       });
    if (!slot.scope || slot.deps != deps) {
        slot.start(make_effect_body(std::move(body)), std::move(deps));
    }
}

} // namespace detail

/// Runs `body` when the component appears, and again when a cell that it read changes.
/// `body` can return a cleanup, which runs before the next run and when the component goes away:
///   Effect([=] { return every(1s, [=] { count = *count + 1; }); });
template <EffectBody F>
void Effect(F body,
            std::source_location site = std::source_location::current()) {
    detail::run_effect(
       std::move(body),
       {},
       site);
}

/// The same, and a change of a key starts the effect again. Give each parameter that `body` captures:
///   Effect(room_id, [=] { return connect(room_id); });
/// A State as a key compares its identity, because the effect tracks the value itself.
/// For more than three keys, use a std::tuple.
template <class K, EffectBody F>
void Effect(K const &key,
            F body,
            std::source_location site = std::source_location::current()) {
    detail::run_effect(
       std::move(body),
       deps(key),
       site);
}

template <class K1, class K2, EffectBody F>
void Effect(K1 const &key1,
            K2 const &key2,
            F body,
            std::source_location site = std::source_location::current()) {
    detail::run_effect(
       std::move(body),
       deps(key1, key2),
       site);
}

template <class K1, class K2, class K3, EffectBody F>
void Effect(K1 const &key1,
            K2 const &key2,
            K3 const &key3,
            F body,
            std::source_location site = std::source_location::current()) {
    detail::run_effect(
       std::move(body),
       deps(
          key1,
          key2,
          key3),
       site);
}

} // namespace composi

#pragma once

#include "composi/composition/chain.hpp"
#include "composi/composition/node.hpp"
#include "composi/reactive/deps.hpp"
#include "composi/reactive/effect_body.hpp"

#include <cstddef>
#include <functional>
#include <memory>
#include <typeinfo>
#include <utility>

namespace composi {

/// The modifier that `effect` makes. Its body runs after the node is in the tree, and again if a value of `deps` changes.
struct EffectModifier : NodeModifier {
    std::function<void()> body;
    Deps deps;
    std::size_t identity;

    explicit EffectModifier(std::function<void()> b,
                            Deps d = {},
                            std::size_t id = 0)
        : body(std::move(b)),
          deps(std::move(d)),
          identity(id) {}

    std::function<void()> make_sink(PlatformHandle) const override {
        return body;
    }
    Deps sink_deps() const override {
        return deps;
    }
    std::size_t identity_salt() const override {
        return identity;
    }
};

/// A side effect for the lifetime of a node: `node | effect([=] { ... })`.
/// It runs again when a cell that it read changes. It can return a cleanup, as for Effect().
/// Give each captured parameter as a key, before the body: `node | effect(id, [=] { ... })`.
struct [[nodiscard("use Effect() for an effect without a node")]] effect {
    std::function<void()> body;
    Deps deps;
    std::size_t identity; // the lambda in the source code, so that one effect never replaces another in place

    template <EffectBody F>
    effect(F f)
        : effect(Keys{}, std::move(f)) {}

    template <class K, EffectBody F>
    effect(K const &key,
           F f)
        : effect(Keys{composi::deps(key)}, std::move(f)) {}

    template <class K1, class K2, EffectBody F>
    effect(K1 const &key1,
           K2 const &key2,
           F f)
        : effect(Keys{composi::deps(key1, key2)}, std::move(f)) {}

    template <class K1, class K2, class K3, EffectBody F>
    effect(K1 const &key1,
           K2 const &key2,
           K3 const &key3,
           F f)
        : effect(
             Keys{composi::deps(
                key1,
                key2,
                key3)},
             std::move(f)) {}

private:
    struct Keys {
        Deps deps;
    };

    template <EffectBody F>
    effect(Keys keys,
           F f)
        : body(detail::make_effect_body(std::move(f))),
          deps(std::move(keys.deps)),
          identity(typeid(F).hash_code()) {}
};

inline Chain operator|(Chain chain,
                       effect e) {
    return wrap(
       std::move(chain),
       std::make_shared<EffectModifier>(
          std::move(e.body),
          std::move(e.deps),
          e.identity));
}

} // namespace composi

#pragma once

#include "composi/composition/build_context.hpp"
#include "composi/composition/chain.hpp"
#include "composi/composition/local.hpp"
#include "composi/composition/node.hpp"
#include "composi/composition/node_builder.hpp"

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <source_location>
#include <span>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>

namespace composi {

/// A node with its own scope and no platform object. A write to a cell that `body` read runs only this body again.
struct ComponentNode : Node {
    std::function<void()> body;
    std::size_t identity;
    std::vector<LocalValue> locals;

    /// `id` separates this component from the other components among its siblings.
    ComponentNode(std::function<void()> b,
                  std::size_t id)
        : body(std::move(b)),
          identity(id) {}

    void apply(PlatformHandle) const override {}
    bool is_grouping() const override {
        return true;
    }
    std::function<void()> const *recompose_body() const override {
        return &body;
    }
    std::span<LocalValue const> provided_locals() const override {
        return locals;
    }
    std::size_t identity_salt() const override {
        return identity;
    }
};

/// Returns the content of a container as one component, so that a change in the content does not run the parent.
/// A container returns this from Node::build_content().
inline NodeList content_scope(NodeBuilder const &content) {
    if (!content) {
        return {};
    }
    return {std::make_shared<ComponentNode>(content.body(), content.identity())};
}

namespace detail {

/// Finds the parameter types of a lambda, for the deduction guide of Component.
template <class F>
struct component_signature : component_signature<decltype(&F::operator())> {};
template <class C, class... P>
struct component_signature<void (C::*)(P...) const> {
    using type = void(P...);
};
template <class C, class... P>
struct component_signature<void (C::*)(P...)> {
    using type = void(P...);
};

/// Mixes the place of a call in the source code into `identity`.
inline std::size_t at_site(std::size_t identity,
                           std::source_location const &site) {
    std::size_t const place = std::hash<std::string_view>{}(site.file_name()) ^ (std::size_t{site.line()} << 16) ^ site.column();
    return identity ^ (place + 0x9e3779b9 + (identity << 6) + (identity >> 2));
}

} // namespace detail

/// A reusable function that declares nodes and has its own scope:
///   Component counter([](State<int> count) { ... });
///   counter(count);
/// Each call in the source code is a different component, so a sibling that comes or goes does not move its state.
/// Calls from the same place, as in a loop, take their identity from their order. Use Keyed() there.
template <class Signature = void()>
class Component;

template <class... Params>
class Component<void(Params...)> {
public:
    explicit Component(std::function<void(Params...)> body)
        : body_(std::move(body)) {}

    void operator()(Params... args,
                    std::source_location site = std::source_location::current()) const {
        emit(
           detail::at_site(body_identity(), site),
           std::nullopt,
           std::move(args)...);
    }

    /// The same as a call, with a key. Keyed() calls it.
    void keyed(std::size_t key,
               Params... args) const {
        emit(
           body_identity(),
           key,
           std::move(args)...);
    }

private:
    std::size_t body_identity() const {
        return body_.target_type().hash_code();
    }

    void emit(std::size_t identity,
              std::optional<std::size_t> key,
              Params... args) const {
        auto node = std::make_shared<ComponentNode>(
           [body = body_, ... args = std::move(args)] {
               body(args...);
           },
           identity);
        node->key = key;
        BuildContext::emit(std::move(node));
    }

    std::function<void(Params...)> body_;
};

template <class F, class Signature = typename detail::component_signature<F>::type>
Component(F) -> Component<Signature>;

/// Declares a component that keeps its state when its position changes. Use it in a loop.
template <class Id, class... Params>
void Keyed(Id const &id,
           Component<void(Params...)> const &component,
           std::type_identity_t<Params>... args) {
    component.keyed(std::hash<Id>{}(id), std::move(args)...);
}

/// Declares `content` with `local` set to `value` for each node inside it.
template <class T>
void ProvideLocal(Local<T> const &local,
                  std::type_identity_t<T> value,
                  NodeBuilder content) {
    auto node = std::make_shared<ComponentNode>(content.body(), content.identity());
    node->locals.push_back(local.with(std::move(value)));
    BuildContext::emit(std::move(node));
}

/// Sets `values` for the node of `chain` and for each node inside it. Use it to write a style modifier.
/// The innermost value wins, so the modifier nearest to a node has priority.
inline Chain wrap_locals(Chain chain,
                         std::vector<LocalValue> values) {
    NodePtr wrapped = std::move(chain).release();
    auto node = std::make_shared<ComponentNode>(
       [wrapped] {
           BuildContext::emit(wrapped);
       },
       0);
    node->key = wrapped->key;
    node->locals = std::move(values);
    return Chain{std::move(node)};
}

} // namespace composi

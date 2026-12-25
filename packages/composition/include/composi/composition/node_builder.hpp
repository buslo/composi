#pragma once

#include "composi/composition/build_context.hpp"
#include "composi/composition/node.hpp"

#include <concepts>
#include <cstddef>
#include <functional>
#include <type_traits>
#include <typeinfo>
#include <utility>

namespace composi {

/// A function that declares nodes. It converts from a lambda, so a container can take `[] { ... }`.
class NodeBuilder {
public:
    NodeBuilder() = default;

    template <class F>
        requires std::invocable<F> && (!std::same_as<std::decay_t<F>, NodeBuilder>)
    NodeBuilder(F body)
        : body_(std::move(body)) {}

    /// Runs the function, and returns the nodes that it declared.
    NodeList build() const {
        return collect_nodes(body_);
    }

    /// True if there is a function.
    explicit operator bool() const {
        return static_cast<bool>(body_);
    }

    std::function<void()> const &body() const {
        return body_;
    }

    /// Declares the nodes in the current builder. A component calls it to place its children.
    void operator()() const {
        if (body_) {
            body_();
        }
    }

    /// A number for the lambda in the source code. Two different lambdas have different numbers.
    std::size_t identity() const {
        return body_.target_type().hash_code();
    }

private:
    std::function<void()> body_;
};

} // namespace composi

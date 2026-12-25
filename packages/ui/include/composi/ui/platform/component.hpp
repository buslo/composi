#pragma once

#include "composi/composition/component.hpp"

#include <functional>
#include <memory>
#include <utility>

namespace composi::ui {

/// A component without a name, for a widget that reads a State or a Local. A change then does not run the caller again.
inline Chain component(std::function<void()> body) {
    return Chain{std::make_shared<ComponentNode>(std::move(body), 0)};
}

/// The same around the node of `chain`, for a modifier. `body` gets that node.
template <class Body>
Chain component_around(Chain chain,
                       Body body) {
    NodePtr wrapped = std::move(chain).release();
    auto const key = wrapped->key;
    auto node = std::make_shared<ComponentNode>(
       [wrapped, body] {
           body(wrapped);
       },
       0);
    node->key = key; // the reconciler reads the outermost key
    return Chain{std::move(node)};
}

} // namespace composi::ui

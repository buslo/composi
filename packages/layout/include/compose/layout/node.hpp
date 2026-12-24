#pragma once

#include "compose/layout/element.hpp"

#include "compose/composition/node.hpp"

#include <memory>

namespace compose::layout {

/// A node with an Element. The Tree calls make_element() once, and update() after that and on each change.
struct LayoutNode : Node {
  virtual std::unique_ptr<Element> make_element() const = 0;

  /// Writes the values of this node to the element from make_element().
  virtual void update(Element & /*element*/) const {}

  void apply(PlatformHandle target) const final { update(*static_cast<Element *>(target)); }
};

} // namespace compose::layout

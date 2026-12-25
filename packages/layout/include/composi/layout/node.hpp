#pragma once

#include "composi/layout/element.hpp"

#include "composi/composition/node.hpp"

#include <memory>
#include <utility>

namespace composi::layout {

/// A node with an Element. The Tree calls make_element() once, and update() after that and on each change.
struct LayoutNode : Node {
    virtual std::unique_ptr<Element> make_element() const = 0;

    /// Writes the values of this node to the element from make_element().
    virtual void update(Element & /*element*/) const {}

    void apply(PlatformHandle target) const final { update(*static_cast<Element *>(target)); }
};

/// A node around one other node, for a modifier. Its element has exactly one child, or more if it adds its own.
struct WrapperNode : LayoutNode {
    NodePtr wrapped;

    /// Takes the key of `node`, because the reconciler reads the outermost key.
    explicit WrapperNode(NodePtr node) : wrapped(std::move(node)) { key = wrapped->key; }

    NodeList build_content() const override { return {wrapped}; }
};

/// An element around one child, with the same size.
class WrapperElement : public Element {
protected:
    Size pick_size(Proposal proposal) override { return children()[0]->measure(proposal); }
    void place_children(Proposal proposal, Size) override { children()[0]->place({}, proposal); }
};

} // namespace composi::layout

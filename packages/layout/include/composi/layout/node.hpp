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

    void apply(PlatformHandle target) const final {
        update(*static_cast<Element *>(target));
    }
};

/// A node around one other node, for a modifier. Its element has exactly one child, or more if it adds its own.
struct WrapperNode : LayoutNode {
    NodePtr wrapped;

    /// Takes the key of `node`, because the reconciler reads the outermost key.
    explicit WrapperNode(NodePtr node)
        : wrapped(std::move(node)) {
        key = wrapped->key;
    }

    NodeList build_content() const override {
        return {wrapped};
    }
};

/// An element around one child, with the same size.
class WrapperElement : public Element {
protected:
    Size pick_size(Proposal proposal) override {
        return children()[0]->measure(proposal);
    }
    void place_children(Proposal proposal,
                        Size) override {
        children()[0]->place({}, proposal);
    }
};

/// The element of KeptAlive: while it is hidden, its child stays alive and takes no space.
/// The platform removes the child from the window, and shows it again.
class KeptAliveElement : public WrapperElement {
public:
    void set(bool hidden) {
        changed_ = changed_ || hidden != is_hidden();
        set_hidden(hidden);
    }

    /// Returns true if the element was hidden or came back since the last call.
    bool take_change() {
        return std::exchange(changed_, false);
    }

protected:
    Size pick_size(Proposal proposal) override {
        return is_hidden() ? Size{} : WrapperElement::pick_size(proposal);
    }
    void place_children(Proposal proposal,
                        Size size) override {
        if (!is_hidden()) {
            WrapperElement::place_children(proposal, size);
        }
    }

private:
    bool changed_ = false;
};

} // namespace composi::layout

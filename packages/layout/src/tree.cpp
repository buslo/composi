#include "composi/layout/tree.hpp"

#include "box_element.hpp"

#include "composi/layout/node.hpp"

#include <memory>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace composi::layout {

Tree::Tree()
    : root_(std::make_unique<BoxElement>()) {}
Tree::~Tree() = default;

PlatformHandle Tree::create(Node const &node,
                            PlatformHandle) {
    for (Node const *link = &node; link != nullptr; link = link->inner.get()) {
        if (auto const *layout_node = dynamic_cast<LayoutNode const *>(link)) {
            Element *element = layout_node->make_element().release(); // destroy() deletes it
            node.apply(element);
            return element;
        }
    }
    throw std::logic_error("composi: this node is not a LayoutNode, so a layout::Tree cannot show it");
}

void Tree::update(PlatformHandle handle,
                  Node const &node) {
    node.apply(handle);
}

void Tree::destroy(PlatformHandle handle) {
    delete static_cast<Element *>(handle);
}

void Tree::arrange(PlatformHandle parent,
                   std::span<PlatformHandle const> children) {
    std::vector<Element *> elements;
    elements.reserve(children.size());
    for (PlatformHandle child : children) {
        elements.push_back(static_cast<Element *>(child));
    }
    Element &target = parent != nullptr ? *static_cast<Element *>(parent) : *root_;
    target.set_children(std::move(elements));
}

void Tree::layout(Size size) {
    root_->reset();
    // Places each child in the whole space: the root has that size, also when its content is smaller.
    for (Element *child : root_->children()) {
        child->place(Alignment{}.place(size, child->measure(size)), size);
    }
}

} // namespace composi::layout

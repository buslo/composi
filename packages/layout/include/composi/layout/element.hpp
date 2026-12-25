#pragma once

#include "composi/layout/geometry.hpp"

#include <span>
#include <utility>
#include <vector>

namespace composi::layout {

/// The live object of a node: it picks its own size, and it places its children.
/// A platform derives its text and its shapes from this class.
class Element {
public:
    Element() = default;
    Element(Element const &) = delete;
    Element &operator=(Element const &) = delete;
    virtual ~Element() = default;

    /// Returns the size that this element picks for the offered space. The result stays cached until reset().
    Size measure(Proposal proposal);

    /// Sets the frame to `origin` with the size for `proposal`, and places the children.
    void place(Point origin, Proposal proposal);

    /// The place in the parent, from the top left corner. place() sets it.
    Rect const &frame() const { return frame_; }

    /// The children in their paint order: a later child is in front.
    std::span<Element *const> children() const { return children_; }
    void set_children(std::vector<Element *> children) { children_ = std::move(children); }

    /// Drops the cached sizes of this element and of all elements below it.
    void reset();

    /// True for an element that takes only the space that its siblings in a stack leave.
    virtual bool is_spacer() const { return false; }

protected:
    virtual Size pick_size(Proposal proposal) = 0;

    /// Calls place() on each child. `proposal` is the one that gave `size`.
    virtual void place_children(Proposal /*proposal*/, Size /*size*/) {}

private:
    std::vector<Element *> children_;
    std::vector<std::pair<Proposal, Size>> cache_;
    Rect frame_;
};

} // namespace composi::layout

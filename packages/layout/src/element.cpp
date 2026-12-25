#include "composi/layout/element.hpp"

namespace composi::layout {

Size Element::measure(Proposal proposal) {
    // A stack measures each child several times, so without a cache the cost grows with the power of the depth.
    for (auto const &[known, size] : cache_) {
        if (known == proposal) {
            return size;
        }
    }
    Size const size = pick_size(proposal);
    cache_.emplace_back(proposal, size);
    return size;
}

void Element::place(Point origin,
                    Proposal proposal) {
    frame_ = {origin, measure(proposal)};
    place_children(proposal, frame_.size);
}

void Element::reset() {
    cache_.clear();
    for (Element *child : children()) { // a hidden one gets its reset in the first layout after it is visible again
        child->reset();
    }
}

} // namespace composi::layout

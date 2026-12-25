#include "drag_box.hpp"

#include "presentation.hpp"

#include <algorithm>
#include <utility>
#include <vector>

namespace composi::ui {
namespace {

/// All live elements, on the one UI thread.
std::vector<DragBoxElement *> &elements() {
    static std::vector<DragBoxElement *> all;
    return all;
}

} // namespace

DragBoxElement::DragBoxElement() {
    elements().push_back(this);
}
DragBoxElement::~DragBoxElement() {
    std::erase(elements(), this);
}

bool DragBoxElement::is_in(WindowElement const &window) {
    return std::ranges::any_of(elements(), [&](DragBoxElement const *box) {
        return box->window() == &window;
    });
}

bool DragBoxElement::avoid(layout::Element const &element,
                           Rect const &buttons,
                           Point origin) {
    bool changed = false;
    for (layout::Element *child : element.children()) {
        if (dynamic_cast<OverlayElement *>(child) != nullptr) {
            continue;
        }
        Rect const rect{origin + child->frame().origin, child->frame().size};
        if (auto *box = dynamic_cast<DragBoxElement *>(child)) {
            Rect const covered = intersection(rect, buttons);
            double const inset = covered.size.height > 0 ? covered.size.width : 0;
            changed = std::exchange(box->inset_, inset) != inset || changed;
        }
        changed = avoid(*child, buttons, rect.origin) || changed;
    }
    return changed;
}

/// Without this, a box with little content is smaller than its Frame.
Size DragBoxElement::pick_size(Proposal proposal) {
    Size const content = children()[0]->measure(proposal);
    return {proposal.width.value_or(content.width), proposal.height.value_or(content.height)};
}

void DragBoxElement::place_children(Proposal proposal,
                                    Size size) {
    if (inset_ > 0) {
        proposal.width = std::max(0.0, size.width - inset_);
    }
    children()[0]->place({}, proposal);
}

} // namespace composi::ui

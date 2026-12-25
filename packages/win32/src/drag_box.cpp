#include "drag_box.hpp"

#include <algorithm>
#include <optional>
#include <vector>

namespace composi::ui {
namespace {

// The buttons are narrower than the ones of a title bar, because an app keeps only kWindowButtonsWidth free for them.
constexpr double kEdge = 3;
constexpr Size kButtons{kWindowButtonsWidth - 2 * kEdge, 28};

/// All live elements, on the one UI thread.
std::vector<DragBoxElement *> &elements() {
    static std::vector<DragBoxElement *> all;
    return all;
}

} // namespace

DragBoxElement::DragBoxElement() { elements().push_back(this); }
DragBoxElement::~DragBoxElement() { std::erase(elements(), this); }

bool DragBoxElement::is_in(WindowElement const &window) {
    return std::ranges::any_of(elements(), [&](DragBoxElement const *box) { return box->window() == &window; });
}

std::optional<Rect> DragBoxElement::buttons_in(WindowElement const &window) {
    auto const found = std::ranges::find_if(elements(), [&](DragBoxElement const *box) { return box->window_buttons && box->window() == &window; });
    if (found == elements().end()) {
        return std::nullopt;
    }
    Rect const box = (*found)->rect_in_window();
    Size const size{kButtons.width, std::min(kButtons.height, box.size.height)};
    Alignment const align = *(*found)->window_buttons;
    Point at = align.place(box.size, size);
    at.x += align.x == Align::Start ? kEdge : align.x == Align::End ? -kEdge : 0;
    return Rect{box.origin + at, size};
}

/// Without this, a box with little content is smaller than its Frame.
Size DragBoxElement::pick_size(Proposal proposal) {
    Size const content = children()[0]->measure(proposal);
    return {proposal.width.value_or(content.width), proposal.height.value_or(content.height)};
}

} // namespace composi::ui

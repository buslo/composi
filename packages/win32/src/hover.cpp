#include "hover.hpp"

#include "presentation.hpp"
#include "safe_area.hpp"
#include "window.hpp"

#include <functional>
#include <optional>
#include <utility>
#include <vector>

namespace composi::ui {
namespace {

/// All live elements, on the one UI thread.
std::vector<HoverElement *> &elements() {
    static std::vector<HoverElement *> all;
    return all;
}

} // namespace

HoverElement::HoverElement() {
    elements().push_back(this);
}
HoverElement::~HoverElement() {
    std::erase(elements(), this);
}

void HoverElement::set(bool hovered,
                       std::function<void(bool)> report) {
    state_ = hovered;
    report_ = std::move(report);
}

void HoverElement::report_all(WindowElement &window,
                              std::optional<Point> pointer) {
    for (HoverElement *element : elements()) {
        if (element->window() != &window && element->window() != nullptr) {
            continue;
        }
        // A scroll or a clip can hide a part of the element.
        bool const hovered = pointer && element->window() != nullptr && contains(element->visible_rect(), *pointer) && !BarElement::covers(*element, *pointer) && !OverlayElement::covers(*element);
        if (hovered != element->state_) {
            element->state_ = hovered;
            element->report_(hovered);
        }
    }
}

} // namespace composi::ui

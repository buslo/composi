#include "focus.hpp"

#include "window.hpp"

#include <functional>
#include <utility>
#include <vector>

namespace composi::ui {
namespace {

/// All live elements, on the one UI thread.
std::vector<FocusElement *> &elements() {
    static std::vector<FocusElement *> all;
    return all;
}

/// Returns the first Visual below `element` that accepts the focus and for which `test` is true, or null.
Visual *find(layout::Element const &element,
             bool (*test)(Visual const &)) {
    if (auto const *visual = dynamic_cast<Visual const *>(&element); visual != nullptr && visual->accepts_focus() && test(*visual)) {
        return const_cast<Visual *>(visual);
    }
    for (layout::Element const *child : element.children()) {
        if (Visual *found = find(*child, test)) {
            return found;
        }
    }
    return nullptr;
}

bool has_focus(Visual const &visual) {
    return visual.window() != nullptr && visual.window()->focused() == &visual;
}

} // namespace

bool FocusElement::is_in(layout::Element const &element) {
    return find(element, has_focus) != nullptr;
}

FocusElement::FocusElement() {
    elements().push_back(this);
}
FocusElement::~FocusElement() {
    std::erase(elements(), this);
}

void FocusElement::set(bool focused,
                       std::function<void(bool)> report) {
    report_ = std::move(report);
    if (focused != state_) {
        state_ = focused;
        changed_ = true;
    }
}

void FocusElement::apply_all() {
    // First give the focus and then take it, so that it goes from one element to the other in one step.
    for (bool const give : {true, false}) {
        for (FocusElement *element : elements()) {
            if (!element->changed_ || element->state_ != give) {
                continue;
            }
            element->changed_ = false;
            Visual *current = find(*element, has_focus);
            if (give && current == nullptr) {
                if (Visual *visual = find(*element, [](Visual const &found) {
                        return found.window() != nullptr;
                    })) {
                    visual->window()->set_focus(visual);
                }
            } else if (!give && current != nullptr) {
                current->window()->set_focus(nullptr);
            }
        }
    }
}

void FocusElement::report_all() {
    for (FocusElement *element : elements()) {
        bool const focused = is_in(*element);
        if (focused != element->state_) {
            element->state_ = focused;
            element->report_(focused);
        }
    }
}

} // namespace composi::ui

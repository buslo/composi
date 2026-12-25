#include "focus.hpp"

#include "presentation.hpp"
#include "visual.hpp"

#include <algorithm>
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

/// Returns the first view below `element` that accepts the focus and for which `test` is true, or nil.
NSView *find_view(layout::Element const &element,
                  bool (*test)(NSView *)) {
    if (auto const *visual = dynamic_cast<Visual const *>(&element)) {
        if (NSView *view = visual->focus_view(); view != nil && test(view)) {
            return view;
        }
    }
    for (layout::Element const *child : element.children()) {
        if (NSView *view = find_view(*child, test)) {
            return view;
        }
    }
    return nil;
}

/// The window of the app keeps its first responder while a popup has the keys.
bool has_focus(NSView *view) {
    return view.window != nil && FocusElement::focused_view(view.window) == view && !OverlayElement::covers(view);
}

} // namespace

NSResponder *FocusElement::focused_view(NSWindow *window) {
    NSResponder *responder = window.firstResponder;
    if ([responder isKindOfClass:NSTextView.class] && static_cast<NSTextView *>(responder).fieldEditor) {
        return static_cast<NSResponder *>(static_cast<NSTextView *>(responder).delegate);
    }
    return responder;
}

NSView *FocusElement::first_key_view(layout::Element const &element) {
    return find_view(element, [](NSView *view) {
        return static_cast<bool>(view.canBecomeKeyView);
    });
}

bool FocusElement::is_in(NSView *view) {
    NSResponder *focused = focused_view(view.window);
    return [focused isKindOfClass:NSView.class] && [static_cast<NSView *>(focused) isDescendantOf:view];
}

bool FocusElement::is_in(layout::Element const &element) {
    return find_view(element, has_focus) != nil;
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
            NSView *current = find_view(*element, has_focus);
            if (give && current == nil) {
                NSView *view = find_view(*element, [](NSView *found) {
                    return found.window != nil;
                });
                [view.window makeFirstResponder:view];
            } else if (!give && current != nil) {
                [current.window makeFirstResponder:nil];
            }
        }
    }
}

void FocusElement::report_all() {
    for (FocusElement *element : elements()) {
        bool const focused = find_view(*element, has_focus) != nil;
        if (focused != element->state_) {
            element->state_ = focused;
            element->report_(focused);
        }
    }
}

} // namespace composi::ui

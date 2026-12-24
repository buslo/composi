#include "hover.hpp"

#include "presentation.hpp"
#include "safe_area.hpp"

#include <functional>
#include <optional>
#include <utility>
#include <vector>

/// A click on a part without a view goes to the view behind, as if this view did not exist.
@interface ComposeHoverView : NSView
@end

@implementation ComposeHoverView

- (BOOL)isFlipped {
    return YES;
}

- (NSView *)hitTest:(NSPoint)point {
    NSView *hit = [super hitTest:point];
    return hit == self ? nil : hit;
}

@end

namespace compose::appkit {
namespace {

/// All live elements, on the one UI thread.
std::vector<HoverElement *> &elements() {
    static std::vector<HoverElement *> all;
    return all;
}

} // namespace

HoverElement::HoverElement() : view_([[ComposeHoverView alloc] initWithFrame:NSZeroRect]) {
    view_.wantsLayer = YES;
    elements().push_back(this);
}

HoverElement::~HoverElement() {
    std::erase(elements(), this);
    [view_ removeFromSuperview];
}

NSView *HoverElement::view() const { return view_; }
CALayer *HoverElement::layer() const { return view_.layer; }

void HoverElement::set(bool hovered, std::function<void(bool)> report) {
    state_ = hovered;
    report_ = std::move(report);
}

void HoverElement::report_all(NSWindow *window, std::optional<NSPoint> pointer) {
    for (HoverElement *element : elements()) {
        NSView *view = element->view_;
        if (view.window != window) {
            continue;
        }
        bool hovered = false;
        if (pointer) {
            NSPoint const inside = [view convertPoint:*pointer fromView:nil];
            // A scroll or a clip can hide a part of the view.
            hovered = NSPointInRect(inside, view.bounds) && NSPointInRect(inside, view.visibleRect) && !BarElement::covers(view, *pointer) && !OverlayElement::covers(view);
        }
        if (hovered != element->state_) {
            element->state_ = hovered;
            element->report_(hovered);
        }
    }
}

} // namespace compose::appkit

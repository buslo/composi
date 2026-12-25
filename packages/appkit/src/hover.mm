#include "hover.hpp"

#include "presentation.hpp"
#include "safe_area.hpp"
#include "transition.hpp"

#include <functional>
#include <optional>
#include <utility>
#include <vector>

/// A click on a part without a view goes to the view behind, as if this view did not exist.
@interface ComposiHoverView : NSView
@end

@implementation ComposiHoverView

- (BOOL)isFlipped {
    return YES;
}

- (NSView *)hitTest:(NSPoint)point {
    NSView *hit = [super hitTest:point];
    return hit == self ? nil : hit;
}

@end

@implementation ComposiPointerView

- (void)followPointer:(NSTrackingAreaOptions)when {
    NSTrackingAreaOptions const options = NSTrackingMouseEnteredAndExited | NSTrackingMouseMoved | NSTrackingInVisibleRect | when;
    [self addTrackingArea:[[NSTrackingArea alloc] initWithRect:NSZeroRect options:options owner:self userInfo:nil]];
}

- (void)setPointer:(std::optional<NSPoint>)pointer {
    _pointer = pointer;
    [self reportHover];
}

- (void)reportHover {
    composi::ui::HoverElement::report_all(self.window, _pointer);
}

- (void)mouseEntered:(NSEvent *)event {
    self.pointer = event.locationInWindow;
}

- (void)mouseMoved:(NSEvent *)event {
    self.pointer = event.locationInWindow;
}

- (void)mouseExited:(NSEvent *)__unused event {
    self.pointer = std::nullopt;
}

@end

namespace composi::ui {
namespace {

/// All live elements, on the one UI thread.
std::vector<HoverElement *> &elements() {
    static std::vector<HoverElement *> all;
    return all;
}

} // namespace

HoverElement::HoverElement()
    : view_([[ComposiHoverView alloc] initWithFrame:NSZeroRect]) {
    view_.wantsLayer = YES;
    elements().push_back(this);
}

HoverElement::~HoverElement() {
    std::erase(elements(), this);
    detach(view_);
}

NSView *HoverElement::view() const {
    return view_;
}
CALayer *HoverElement::layer() const {
    return view_.layer;
}

void HoverElement::set(bool hovered,
                       std::function<void(bool)> report) {
    state_ = hovered;
    report_ = std::move(report);
}

void HoverElement::report_all(NSWindow *window,
                              std::optional<NSPoint> pointer) {
    for (HoverElement *element : elements()) {
        NSView *view = element->view_;
        if (view.window != window && view.window != nil) {
            continue;
        }
        bool hovered = false;
        if (pointer && is_in_use(view)) { // a hidden element is not hovered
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

} // namespace composi::ui

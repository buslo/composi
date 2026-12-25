#include "drag_box.hpp"

#include <algorithm>
#include <optional>
#include <vector>

@interface ComposiDragView : NSView
@end

@implementation ComposiDragView

- (BOOL)isFlipped {
    return YES;
}

/// The view moves the window itself, so it needs the events.
- (BOOL)mouseDownCanMoveWindow {
    return NO;
}

/// As for a title bar, the first click on an inactive window can move it.
- (BOOL)acceptsFirstMouse:(NSEvent *)__unused event {
    return YES;
}

- (void)mouseDown:(NSEvent *)event {
    if (event.clickCount != 2) {
        [self.window performWindowDragWithEvent:event];
        return;
    }
    // "Double-click a window's title bar to ..." in the system settings.
    NSString *action = [NSUserDefaults.standardUserDefaults stringForKey:@"AppleActionOnDoubleClick"];
    if ([action isEqualToString:@"Minimize"]) {
        [self.window performMiniaturize:nil];
    } else if (![action isEqualToString:@"None"]) {
        [self.window performZoom:nil];
    }
}

@end

namespace composi::ui {
namespace {

/// All live elements, on the one UI thread.
std::vector<DragBoxElement *> &elements() {
    static std::vector<DragBoxElement *> all;
    return all;
}

} // namespace

DragBoxElement::DragBoxElement()
    : view_([[ComposiDragView alloc] initWithFrame:NSZeroRect]) {
    view_.wantsLayer = YES;
    elements().push_back(this);
}

DragBoxElement::~DragBoxElement() {
    std::erase(elements(), this);
    detach(view_);
}

NSView *DragBoxElement::view() const {
    return view_;
}
CALayer *DragBoxElement::layer() const {
    return view_.layer;
}

bool DragBoxElement::is_in(NSWindow *window) {
    return std::ranges::any_of(elements(), [=](DragBoxElement const *box) {
        return box->view_.window == window;
    });
}

DragBoxElement const *DragBoxElement::with_buttons(NSWindow *window) {
    auto const found = std::ranges::find_if(elements(), [=](DragBoxElement const *box) {
        return box->window_buttons && box->view_.window == window;
    });
    return found == elements().end() ? nullptr : *found;
}

/// Without this, a box with little content is smaller than its Frame.
Size DragBoxElement::pick_size(Proposal proposal) {
    Size const content = children()[0]->measure(proposal);
    return {proposal.width.value_or(content.width), proposal.height.value_or(content.height)};
}

} // namespace composi::ui

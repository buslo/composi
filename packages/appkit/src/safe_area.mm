#include "safe_area.hpp"

#include <optional>
#include <stdexcept>

@interface ComposiBarView : NSView
@property(nonatomic, weak) NSView *scroll; // the scroll view behind the bar
@end

@implementation ComposiBarView

- (BOOL)isFlipped {
    return YES;
}

- (BOOL)mouseDownCanMoveWindow {
    return NO;
}

/// The bar keeps these. The window gives an event that nobody uses to the row behind the bar.
- (void)mouseDown:(NSEvent *)__unused event {
}

- (void)mouseUp:(NSEvent *)__unused event {
}

@end

namespace composi::ui {

SafeArea &SafeAreaInsetElement::inner() const {
    auto *area = dynamic_cast<SafeArea *>(children()[0]);
    if (area == nullptr || !area->accepts_insets()) {
        throw std::logic_error("SafeAreaInset must come directly after a vertical Scroll, or after another SafeAreaInset");
    }
    return *area;
}

double SafeAreaInsetElement::inset(std::optional<double> width) {
    double const own = children().size() > 1 ? children()[1]->measure({width, std::nullopt}).height : length;
    Insets all = insets;
    (edge == Edge::Top ? all.top : all.bottom) += own;
    inner().insets = all;
    return own;
}

Size SafeAreaInsetElement::pick_size(Proposal proposal) {
    inset(proposal.width);
    return children()[0]->measure(proposal);
}

void SafeAreaInsetElement::place_children(Proposal proposal,
                                          Size size) {
    double const own = inset(size.width);
    children()[0]->place({}, proposal);
    if (children().size() > 1) {
        children()[1]->place(
           {0, edge == Edge::Top ? insets.top : size.height - insets.bottom - own},
           {size.width, std::nullopt});
        static_cast<BarElement *>(children()[1])->set_scroll(scroll_view());
    }
}

BarElement::BarElement()
    : view_([[ComposiBarView alloc] initWithFrame:NSZeroRect]) {
    view_.wantsLayer = YES;
}
BarElement::~BarElement() {
    detach(view_);
}

NSView *BarElement::view() const {
    return view_;
}
CALayer *BarElement::layer() const {
    return view_.layer;
}
void BarElement::set_scroll(NSView *scroll) {
    view_.scroll = scroll;
}

bool BarElement::covers(NSView *view,
                        NSPoint pointer) {
    NSView *root = view.window.contentView;
    for (NSView *hit = [root hitTest:[root.superview convertPoint:pointer fromView:nil]]; hit != nil; hit = hit.superview) {
        if ([hit isKindOfClass:ComposiBarView.class]) {
            NSView *scroll = static_cast<ComposiBarView *>(hit).scroll;
            if (scroll != nil && [view isDescendantOf:scroll]) {
                return true;
            }
        }
    }
    return false;
}

} // namespace composi::ui

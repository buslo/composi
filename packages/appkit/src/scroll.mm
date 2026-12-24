#include "scroll.hpp"

#include <algorithm>

@interface ComposeDocumentView : NSView
@end

@implementation ComposeDocumentView

- (BOOL)isFlipped {
    return YES;
}

- (BOOL)mouseDownCanMoveWindow {
    return NO;
}

@end

@interface ComposeScrollView : NSScrollView
@end

@implementation ComposeScrollView

/// AppKit keeps the clicks over the insets away from the content. Here only a bar does that, and it is in front.
- (NSView *)hitTest:(NSPoint)point {
    NSView *hit = [super hitTest:point];
    if (hit == nil || [hit isKindOfClass:NSScroller.class] || [hit isDescendantOf:self.contentView]) {
        return hit;
    }
    NSView *content = [self.documentView hitTest:[self.contentView convertPoint:point fromView:self.superview]];
    return content != nil ? content : hit;
}

@end

namespace compose::appkit {

ScrollElement::ScrollElement() : view_([[ComposeScrollView alloc] initWithFrame:NSZeroRect]), document_([[ComposeDocumentView alloc] initWithFrame:NSZeroRect]) {
    view_.wantsLayer = YES;
    document_.wantsLayer = YES;
    view_.drawsBackground = NO;
    view_.hasVerticalScroller = YES;
    view_.autohidesScrollers = YES;
    view_.scrollerStyle = NSScrollerStyleOverlay; // the scroll bar takes no space from the content
    view_.horizontalScrollElasticity = NSScrollElasticityNone;
    view_.automaticallyAdjustsContentInsets = NO; // for a window without a title bar
    view_.documentView = document_;
}

ScrollElement::~ScrollElement() { [view_ removeFromSuperview]; }

bool ScrollElement::is_at_end() const { return NSMaxY(view_.contentView.bounds) >= content_.height + placed_insets_.bottom - 1; }

Size ScrollElement::pick_size(Proposal proposal) {
    if (proposal.width && proposal.height) {
        return {*proposal.width, *proposal.height};
    }
    Size const content = children()[0]->measure({proposal.width, std::nullopt});
    return {proposal.width.value_or(content.width), proposal.height.value_or(content.height + insets.top + insets.bottom)};
}

void ScrollElement::place_children(Proposal, Size size) {
    follow_end_ = start == Align::End && is_at_end(); // before the new sizes, because they move the end
    Proposal const space{size.width, std::nullopt};
    double const height = children()[0]->measure(space).height;
    // Content that is too short for a scroll goes to its start side.
    double const visible = size.height - insets.top - insets.bottom;
    children()[0]->place({0, aligned(start, std::max(visible, height), height)}, space);
}

void ScrollElement::placed() {
    Size const viewport{view_.bounds.size.width, view_.bounds.size.height};
    Size const content{viewport.width, std::max(viewport.height - insets.top - insets.bottom, children()[0]->frame().size.height)};
    if (viewport == viewport_ && content == content_ && insets == placed_insets_) {
        return; // a scroll that moves now continues
    }
    NSClipView *clip = view_.contentView;
    NSRect target = clip.bounds;
    bool const at_start = target.origin.y <= -placed_insets_.top;
    viewport_ = viewport;
    content_ = content;
    placed_insets_ = insets;
    view_.contentInsets = NSEdgeInsetsMake(insets.top, 0, insets.bottom, 0);
    document_.frame = NSMakeRect(0, 0, content.width, content.height);
    target.size = clip.bounds.size;
    if (follow_end_) {
        target.origin.y = content.height + insets.bottom;
    } else if (at_start) {
        target.origin.y = -insets.top;
    }
    [clip scrollToPoint:[clip constrainBoundsRect:target].origin];
    [view_ reflectScrolledClipView:clip];
}

} // namespace compose::appkit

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

namespace compose::appkit {

ScrollElement::ScrollElement() : view_([[NSScrollView alloc] initWithFrame:NSZeroRect]), document_([[ComposeDocumentView alloc] initWithFrame:NSZeroRect]) {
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

bool ScrollElement::is_at_end() const { return NSMaxY(view_.contentView.bounds) >= content_.height - 1; }

Size ScrollElement::pick_size(Proposal proposal) {
    if (proposal.width && proposal.height) {
        return {*proposal.width, *proposal.height};
    }
    Size const content = children()[0]->measure({proposal.width, std::nullopt});
    return {proposal.width.value_or(content.width), proposal.height.value_or(content.height)};
}

void ScrollElement::place_children(Proposal, Size size) {
    follow_end_ = start == Align::End && is_at_end(); // before the new sizes, because they move the end
    Proposal const space{size.width, std::nullopt};
    double const height = children()[0]->measure(space).height;
    // Content that is too short for a scroll goes to its start side.
    children()[0]->place({0, aligned(start, std::max(size.height, height), height)}, space);
}

void ScrollElement::placed() {
    Size const viewport{view_.bounds.size.width, view_.bounds.size.height};
    Size const content{viewport.width, std::max(viewport.height, children()[0]->frame().size.height)};
    if (viewport == viewport_ && content == content_) {
        return; // a scroll that moves now continues
    }
    viewport_ = viewport;
    content_ = content;
    document_.frame = NSMakeRect(0, 0, content.width, content.height);
    NSClipView *clip = view_.contentView;
    NSRect target = clip.bounds;
    if (follow_end_) {
        target.origin.y = content.height;
    }
    [clip scrollToPoint:[clip constrainBoundsRect:target].origin];
    [view_ reflectScrolledClipView:clip];
}

} // namespace compose::appkit

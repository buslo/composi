#include "scroll.hpp"

#include "focus.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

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
namespace {

/// All live elements, on the one UI thread.
std::vector<ScrollElement *> &elements() {
    static std::vector<ScrollElement *> all;
    return all;
}

} // namespace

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
    elements().push_back(this);
}

ScrollElement::~ScrollElement() {
    std::erase(elements(), this);
    [view_ removeFromSuperview];
}

bool ScrollElement::request_rows() {
    bool requested = false;
    for (ScrollElement *element : elements()) {
        NSRect const visible = element->view_.contentView.bounds;
        bool const has_focus = !element->lazy_.empty() && FocusElement::is_in(element->document_);
        for (Lazy const &lazy : element->lazy_) {
            layout::Element const *focused = nullptr;
            if (has_focus) {
                auto const rows = lazy.column->children();
                auto const it = std::ranges::find_if(rows, [](layout::Element const *row) { return FocusElement::is_in(*row); });
                focused = it != rows.end() ? *it : nullptr;
            }
            requested |= lazy.column->show(NSMinY(visible) - lazy.y, NSMaxY(visible) - lazy.y, focused);
        }
    }
    return requested;
}

void ScrollElement::find_lazy(layout::Element &element, double y) {
    y += element.frame().origin.y;
    if (auto *column = dynamic_cast<layout::LazyColumnElement *>(&element)) {
        lazy_.push_back({column, y});
    } else if (dynamic_cast<ScrollElement *>(&element) == nullptr) { // a scroll inside this one has its own visible part
        for (layout::Element *child : element.children()) {
            find_lazy(*child, y);
        }
    }
}

std::optional<double> ScrollElement::anchor() const {
    for (Lazy const &lazy : lazy_) {
        if (auto const top = lazy.column->anchor()) {
            return lazy.y + *top;
        }
    }
    return std::nullopt;
}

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
    lazy_.clear();
    find_lazy(*children()[0], 0);
}

void ScrollElement::placed() {
    Size const viewport{view_.bounds.size.width, view_.bounds.size.height};
    Size const content{viewport.width, std::max(viewport.height - insets.top - insets.bottom, children()[0]->frame().size.height)};
    NSClipView *clip = view_.contentView;
    NSRect target = clip.bounds;
    double const kept = anchor().value_or(target.origin.y);
    if (viewport == viewport_ && content == content_ && insets == placed_insets_ && std::abs(kept - target.origin.y) < 0.5) {
        return; // a scroll that moves now continues
    }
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
    } else {
        target.origin.y = kept;
    }
    [clip scrollToPoint:[clip constrainBoundsRect:target].origin];
    [view_ reflectScrolledClipView:clip];
}

} // namespace compose::appkit

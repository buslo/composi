#include "scroll.hpp"

#include "accessibility.hpp"
#include "focus.hpp"
#include "presentation.hpp"
#include "transition.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

@interface ComposiDocumentView : NSView
@property(nonatomic) composi::ui::ScrollElement *element; // null after the element is gone
@end

@implementation ComposiDocumentView

- (BOOL)isFlipped {
    return YES;
}

- (BOOL)mouseDownCanMoveWindow {
    return NO;
}

- (NSArray *)accessibilityChildren {
    return _element != nullptr ? composi::ui::accessibility_children(*_element, self) : @[];
}

- (id)accessibilityHitTest:(NSPoint)point {
    return composi::ui::accessibility_hit(self, point);
}

@end

@interface ComposiScrollView : NSScrollView
@end

@implementation ComposiScrollView {
    BOOL _passesOn; // the current gesture goes to the scroll around this one
}

/// Without this, AppKit turns its smooth scroll off, because the class overrides scrollWheel:.
+ (BOOL)isCompatibleWithResponsiveScrolling {
    return YES;
}

/// The items of a menu are directly in the menu for VoiceOver.
- (BOOL)isAccessibilityElement {
    return !composi::ui::OverlayElement::is_in_menu(self);
}

/// AppKit drops a scroll in the other direction. Here it goes to the scroll around this one.
/// The start of a gesture decides, so that a finger that moves a little to the side does not change the target.
- (void)scrollWheel:(NSEvent *)event {
    BOOL const isWheel = event.phase == NSEventPhaseNone && event.momentumPhase == NSEventPhaseNone;
    if (isWheel || event.phase == NSEventPhaseMayBegin || event.phase == NSEventPhaseBegan) {
        double const x = std::abs(event.scrollingDeltaX);
        double const y = std::abs(event.scrollingDeltaY);
        _passesOn = self.enclosingScrollView != nil && (self.hasVerticalScroller ? x > y : y > x);
    }
    if (_passesOn) {
        [self.nextResponder scrollWheel:event];
    } else {
        [super scrollWheel:event];
    }
}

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

namespace composi::ui {
namespace {

/// All live elements, on the one UI thread.
std::vector<ScrollElement *> &elements() {
    static std::vector<ScrollElement *> all;
    return all;
}

} // namespace

ScrollElement::ScrollElement(Axis axis)
    : axis_(axis),
      view_([[ComposiScrollView alloc] initWithFrame:NSZeroRect]),
      document_([[ComposiDocumentView alloc] initWithFrame:NSZeroRect]) {
    view_.wantsLayer = YES;
    document_.wantsLayer = YES;
    document_.element = this;
    view_.drawsBackground = NO;
    view_.hasVerticalScroller = axis == Axis::Vertical;
    view_.hasHorizontalScroller = axis == Axis::Horizontal;
    view_.autohidesScrollers = YES;
    view_.scrollerStyle = NSScrollerStyleOverlay; // the scroll bar takes no space from the content
    if (axis == Axis::Vertical) {
        view_.horizontalScrollElasticity = NSScrollElasticityNone;
    } else {
        view_.verticalScrollElasticity = NSScrollElasticityNone;
    }
    view_.automaticallyAdjustsContentInsets = NO; // for a window without a title bar
    view_.documentView = document_;
    elements().push_back(this);
}

ScrollElement::~ScrollElement() {
    std::erase(elements(), this);
    document_.element = nullptr;
    detach(view_);
}

NSView *ScrollElement::content_view() const {
    return document_;
}

bool ScrollElement::request_items() {
    bool requested = false;
    for (ScrollElement *element : elements()) {
        if (!is_in_use(element->view_)) {
            continue; // it is hidden, so it had no layout and its lazy stacks can be gone
        }
        element->reveal_items();
        NSRect const visible = element->view_.contentView.bounds;
        double const start = element->along(visible.origin);
        double const end = start + element->along(Size{visible.size.width, visible.size.height});
        bool const has_focus = !element->lazy_.empty() && FocusElement::is_in(element->document_);
        for (Lazy const &lazy : element->lazy_) {
            layout::Element const *focused = nullptr;
            if (has_focus) {
                auto const items = lazy.stack->children();
                auto const it = std::ranges::find_if(items, [](layout::Element const *item) {
                    return FocusElement::is_in(*item);
                });
                focused = it != items.end() ? *it : nullptr;
            }
            requested |= lazy.stack->show(
               start - lazy.offset,
               end - lazy.offset,
               focused);
        }
    }
    return requested;
}

void ScrollElement::reveal_items() {
    for (Lazy const &lazy : lazy_) {
        auto const part = lazy.stack->take_reveal();
        if (!part) {
            continue;
        }
        NSClipView *clip = view_.contentView;
        NSRect target = clip.bounds;
        double const now = along(target.origin);
        double const length = along(Size{target.size.width, target.size.height});
        // At an end, what is next to the list is visible too, if there is space.
        double const start = part->start <= 0 && lazy.offset + part->end <= length ? -placed_insets_.top : lazy.offset + part->start - placed_insets_.top;
        double const last = lazy.offset + part->end + placed_insets_.bottom - length;
        bool const is_last = part->end >= along(lazy.stack->frame().size) - 0.5 && along(content_) - lazy.offset - part->start <= length;
        double const end = is_last ? along(content_) + placed_insets_.bottom - length : last;
        double const next = start < now ? start : std::max(now, std::min(end, start));
        if (std::abs(next - now) < 0.5) {
            continue;
        }
        (axis_ == Axis::Vertical ? target.origin.y : target.origin.x) = next;
        [clip scrollToPoint:[clip constrainBoundsRect:target].origin];
        [view_ reflectScrolledClipView:clip];
    }
}

void ScrollElement::find_lazy(layout::Element &element,
                              double offset) {
    offset += axis_ == Axis::Vertical ? element.frame().origin.y : element.frame().origin.x;
    if (auto *stack = dynamic_cast<layout::LazyStackElement *>(&element)) {
        if (stack->axis() == axis_) {
            lazy_.push_back({stack, offset});
            stack->connect();
        }
    } else if (dynamic_cast<ScrollElement *>(&element) == nullptr && dynamic_cast<OverlayElement *>(&element) == nullptr) { // these have their own visible part
        for (layout::Element *child : element.children()) {
            find_lazy(*child, offset);
        }
    }
}

std::optional<double> ScrollElement::anchor() const {
    for (Lazy const &lazy : lazy_) {
        if (auto const start = lazy.stack->anchor()) {
            return lazy.offset + *start;
        }
    }
    return std::nullopt;
}

bool ScrollElement::is_at_end() const {
    NSRect const visible = view_.contentView.bounds;
    return along(NSMakePoint(NSMaxX(visible), NSMaxY(visible))) >= along(content_) + placed_insets_.bottom - 1;
}

Proposal ScrollElement::space_for_content(Proposal proposal) const {
    return axis_ == Axis::Vertical ? Proposal{proposal.width, std::nullopt} : Proposal{std::nullopt, proposal.height};
}

Size ScrollElement::pick_size(Proposal proposal) {
    if (axis_ == Axis::Horizontal) {
        Size const content = children()[0]->measure(space_for_content(proposal));
        return {
            proposal.width.value_or(content.width),
            std::min(content.height, proposal.height.value_or(content.height)),
        };
    }
    if (proposal.width && proposal.height) {
        return {*proposal.width, *proposal.height};
    }
    Size const content = children()[0]->measure(space_for_content(proposal));
    return {
        proposal.width.value_or(content.width),
        proposal.height.value_or(content.height + insets.top + insets.bottom),
    };
}

void ScrollElement::place_children(Proposal,
                                   Size size) {
    follow_end_ = start == Align::End && is_at_end(); // before the new sizes, because they move the end
    Proposal const space = space_for_content(size);
    double const length = along(children()[0]->measure(space));
    // Content that is too short for a scroll goes to its start side.
    double const visible = along(size) - insets.top - insets.bottom;
    double const offset = aligned(
       start,
       std::max(visible, length),
       length);
    children()[0]->place(axis_ == Axis::Vertical ? Point{0, offset} : Point{offset, 0}, space);
    lazy_.clear();
    find_lazy(*children()[0], 0);
}

void ScrollElement::placed() {
    bool const vertical = axis_ == Axis::Vertical;
    Size const viewport{view_.bounds.size.width, view_.bounds.size.height};
    Size const child = children()[0]->frame().size;
    Size const content = vertical ? Size{viewport.width, std::max(viewport.height - insets.top - insets.bottom, child.height)}
                                  : Size{std::max(viewport.width, child.width), viewport.height};
    NSClipView *clip = view_.contentView;
    NSRect target = clip.bounds;
    double const now = along(target.origin);
    double const kept = anchor().value_or(now);
    if (viewport == viewport_ && content == content_ && insets == placed_insets_ && std::abs(kept - now) < 0.5) {
        return; // a scroll that moves now continues
    }
    bool const at_start = now <= -placed_insets_.top;
    viewport_ = viewport;
    content_ = content;
    placed_insets_ = insets;
    view_.contentInsets = NSEdgeInsetsMake(
       insets.top,
       0,
       insets.bottom,
       0);
    document_.frame = NSMakeRect(
       0,
       0,
       content.width,
       content.height);
    target.size = clip.bounds.size;
    double const next = follow_end_ ? along(content) + insets.bottom : at_start ? -insets.top
                                                                                : kept;
    (vertical ? target.origin.y : target.origin.x) = next;
    [clip scrollToPoint:[clip constrainBoundsRect:target].origin];
    [view_ reflectScrolledClipView:clip];
}

} // namespace composi::ui

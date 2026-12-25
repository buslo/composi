#include "presentation.hpp"

#include "accessibility.hpp"
#include "composi/ui/platform/component.hpp"
#include "composi/ui/platform/locals.hpp"
#include "focus.hpp"

#include "composi/ui/widgets.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

/// Takes each click, scroll, and key that the panel does not use.
@interface ComposiOverlayView : NSView
@property(nonatomic) composi::ui::OverlayElement *element; // null after the element is gone
@end

@implementation ComposiOverlayView

- (BOOL)isFlipped {
    return YES;
}

- (BOOL)mouseDownCanMoveWindow {
    return NO;
}

- (NSView *)hitTest:(NSPoint)point {
    return composi::ui::is_leaving(self) ? nil : [super hitTest:point];
}

- (BOOL)acceptsFirstResponder {
    return _element != nullptr;
}

/// Tab goes only to the content.
- (BOOL)canBecomeKeyView {
    return NO;
}

- (void)mouseDown:(NSEvent *)event {
    if (_element != nullptr) {
        _element->clicked([self convertPoint:event.locationInWindow fromView:nil]);
    }
}

- (void)rightMouseDown:(NSEvent *)event {
    [self mouseDown:event];
}

- (void)scrollWheel:(NSEvent *)__unused event {
}

- (BOOL)isAccessibilityElement {
    return _element != nullptr;
}

- (BOOL)isAccessibilityModal {
    return YES;
}

- (NSAccessibilityRole)accessibilityRole {
    return _element != nullptr ? _element->native_role() : NSAccessibilityUnknownRole;
}

- (NSRect)accessibilityFrame {
    if (_element == nullptr || self.window == nil) {
        return NSZeroRect;
    }
    composi::layout::Rect const &panel = _element->children()[0]->frame();
    NSRect const frame = NSMakeRect(panel.origin.x, panel.origin.y, panel.size.width, panel.size.height);
    return [self.window convertRectToScreen:[self convertRect:frame toView:nil]];
}

- (NSArray *)accessibilityChildren {
    return _element != nullptr ? composi::ui::accessibility_children(*_element, self) : @[];
}

- (id)accessibilityHitTest:(NSPoint)point {
    return composi::ui::accessibility_hit(self, point);
}

@end

namespace composi::ui {
namespace {

/// All live elements, on the one UI thread, in the order in which they opened.
std::vector<OverlayElement *> &elements() {
    static std::vector<OverlayElement *> all;
    return all;
}

/// A view that gets the focus back.
struct WeakView {
    __weak NSView *view;
};
std::vector<WeakView> &lost_focus() {
    static std::vector<WeakView> all;
    return all;
}

void collect(layout::Element const &element, std::vector<std::pair<OverlayElement *, NSView *>> &found) {
    for (layout::Element *child : element.children()) {
        if (auto *overlay = dynamic_cast<OverlayElement *>(child)) {
            found.emplace_back(overlay, static_cast<AnchorElement const &>(element).view());
        }
        collect(*child, found);
    }
}

} // namespace

OverlayElement::OverlayElement(OverlayKind kind) : kind_(kind), view_([[ComposiOverlayView alloc] initWithFrame:NSZeroRect]) {
    static std::size_t count = 0;
    number_ = ++count;
    view_.wantsLayer = YES;
    view_.focusRingType = NSFocusRingTypeNone;
    view_.element = this;
    if (kind == OverlayKind::Dialog) {
        view_.layer.backgroundColor = [NSColor colorWithWhite:0 alpha:0.3].CGColor;
    }
    elements().push_back(this);
}

OverlayElement::~OverlayElement() {
    std::erase(elements(), this);
    lost_focus().push_back({old_focus_});
    view_.element = nullptr;
    if (!is_leaving_) {
        [view_ removeFromSuperview]; // also if the overlay around it has a way out
    }
}

/// The dark background only fades, and the panel in front of it also changes its size a little.
/// A menu opens at once, as in macOS.
void OverlayElement::animate_in_once() {
    if (!std::exchange(is_inserted, false) || is_menu() || !can_animate(view_)) {
        return;
    }
    AnimationOptions const options{.duration = 0.15, .curve = Curve::EaseOut};
    animate_in(view_, {.animation = options});
    if (NSView *panel = view_.subviews.firstObject) {
        animate_in(panel, {.opacity = 1, .scale = 0.95, .animation = options});
    }
}

double OverlayElement::start_exit() {
    is_leaving_ = true;
    view_.layer.zPosition = 1e6; // the content behind it can get more layers during the way out
    Transition const fade{.animation = {.duration = 0.12, .curve = Curve::EaseOut}};
    animate_out(view_, fade);
    return fade.animation.duration;
}

NSView *OverlayElement::view() const { return view_; }

std::vector<OverlayElement *> OverlayElement::find_all(layout::Element const &element) {
    std::vector<std::pair<OverlayElement *, NSView *>> found;
    collect(element, found);
    std::vector<OverlayElement *> overlays;
    for (auto const &[overlay, anchor] : found) {
        overlay->anchor_ = anchor;
        overlays.push_back(overlay);
    }
    std::ranges::sort(overlays, {}, &OverlayElement::number_);
    return overlays;
}

OverlayElement *OverlayElement::front(NSWindow *window) {
    for (auto it = elements().rbegin(); window != nil && it != elements().rend(); ++it) {
        if ((*it)->view_.window == window) {
            return *it;
        }
    }
    return nullptr;
}

bool OverlayElement::is_in_menu(NSView *view) {
    return std::ranges::any_of(elements(), [=](OverlayElement const *element) { return element->is_menu() && [view isDescendantOf:element->view_]; });
}

NSAccessibilityRole OverlayElement::native_role() const {
    return is_menu() ? NSAccessibilityMenuRole : kind_ == OverlayKind::Popover ? NSAccessibilityPopoverRole : NSAccessibilitySheetRole;
}

bool OverlayElement::covers(NSView *view) {
    OverlayElement const *overlay = front(view.window);
    return overlay != nullptr && ![view isDescendantOf:overlay->view_];
}

void OverlayElement::move_focus() {
    auto const all_lost = std::exchange(lost_focus(), {});
    for (WeakView const &lost : all_lost) {
        NSView *view = lost.view;
        // Only if the focus went away with the overlay.
        if (view.window != nil && view.window.firstResponder == view.window) {
            [view.window makeFirstResponder:view];
        }
    }
    for (OverlayElement *element : elements()) {
        NSWindow *window = element->view_.window;
        if (window == nil || std::exchange(element->has_focus_, true)) {
            continue;
        }
        NSResponder *old = FocusElement::focused_view(window);
        element->old_focus_ = [old isKindOfClass:NSView.class] ? static_cast<NSView *>(old) : nil;
        for (WeakView const &lost : all_lost) { // a menu item can close its menu and open a dialog in one step
            if (element->old_focus_ == nil && lost.view.window == window) {
                element->old_focus_ = lost.view;
            }
        }
        NSView *first = FocusElement::first_key_view(*element);
        [window makeFirstResponder:first != nil ? first : element->view_];
    }
}

bool OverlayElement::escape(NSWindow *window) {
    OverlayElement const *overlay = front(window);
    if (overlay == nullptr || overlay->kind_ == OverlayKind::Dialog) {
        return false;
    }
    overlay->dismiss();
    return true;
}

bool OverlayElement::has_in_panel(NSPoint point) const {
    layout::Rect const &panel = children()[0]->frame();
    return NSPointInRect(point, NSMakeRect(panel.origin.x, panel.origin.y, panel.size.width, panel.size.height));
}

/// A click outside of a menu also closes the menus behind it, up to the one that has the click.
void OverlayElement::clicked(NSPoint point) {
    if (kind_ == OverlayKind::Dialog || has_in_panel(point)) {
        return;
    }
    dismiss();
    if (kind_ != OverlayKind::SubMenu) {
        return;
    }
    auto const self = std::ranges::find(elements(), this);
    for (auto it = std::make_reverse_iterator(self); it != elements().rend(); ++it) {
        OverlayElement const &behind = **it;
        if (behind.view_.window != view_.window) {
            continue;
        }
        if (!behind.is_menu() || behind.has_in_panel(point)) {
            return;
        }
        behind.dismiss();
        if (behind.kind_ == OverlayKind::Menu) {
            return; // the first level
        }
    }
}

void OverlayElement::update_layout(layout::Size window) {
    NSRect const frame = [view_ convertRect:anchor_.bounds fromView:anchor_];
    anchor_frame_ = {{frame.origin.x, frame.origin.y}, {frame.size.width, frame.size.height}};
    if (anchor_point) {
        anchor_frame_ = {{frame.origin.x + anchor_point->x, frame.origin.y + anchor_point->y}, {}};
    }
    place({}, window);
}

void OverlayElement::place_children(layout::Proposal, layout::Size size) { place_panel(kind_, *children()[0], anchor_frame_, size); }

namespace {

struct OverlayNode : layout::LayoutNode {
    OverlayKind kind;
    std::function<void(bool)> write;
    std::optional<layout::Point> at;
    NodeBuilder content;

    OverlayNode(OverlayKind k, std::function<void(bool)> w, std::optional<layout::Point> p, NodeBuilder c) : kind(k), write(std::move(w)), at(p), content(std::move(c)) {}

    NodeList build_content() const override { return overlay_panel(kind, content); }
    std::size_t identity_salt() const override { return content.identity() ^ static_cast<std::size_t>(kind); }
    std::unique_ptr<layout::Element> make_element() const override { return std::make_unique<OverlayElement>(kind); }
    void update(layout::Element &element) const override {
        auto &overlay = static_cast<OverlayElement &>(element);
        overlay.dismiss = [write = write] { write(false); };
        overlay.anchor_point = at;
    }
};

struct AnchorNode : layout::WrapperNode {
    NodePtr overlay; // null while it is closed
    AnchorNode(NodePtr node, NodePtr o) : WrapperNode(std::move(node)), overlay(std::move(o)) {}
    NodeList build_content() const override { return overlay ? NodeList{wrapped, overlay} : NodeList{wrapped}; }
    std::unique_ptr<layout::Element> make_element() const override { return std::make_unique<AnchorElement>(); }
};

} // namespace

Chain present(Chain chain, OverlayKind kind, StateFlag open, NodeBuilder content, std::function<std::optional<layout::Point>()> at) {
    return component_around(std::move(chain), [=](NodePtr const &wrapped) {
        NodePtr overlay = open.read() ? std::make_shared<OverlayNode>(kind, open.write, at ? at() : std::nullopt, content) : nullptr;
        BuildContext::emit(std::make_shared<AnchorNode>(wrapped, std::move(overlay)));
    });
}

} // namespace composi::ui

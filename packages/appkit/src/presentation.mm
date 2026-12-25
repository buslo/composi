#include "presentation.hpp"

#include "accessibility.hpp"
#include "app.hpp"
#include "composi/ui/platform/component.hpp"
#include "composi/ui/platform/locals.hpp"
#include "drag_drop.hpp"
#include "focus.hpp"
#include "hover.hpp"
#include "popup.hpp"

#include "composi/ui/widgets.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

/// Takes each click, scroll, and key that the panel does not use.
@interface ComposiOverlayView : ComposiPointerView <NSWindowDelegate>
@property(nonatomic) composi::ui::OverlayElement *element; // null after the element is gone
@property(nonatomic, readonly) BOOL hasPanel;              // false for the one that only covers the window behind a popup
@end

@implementation ComposiOverlayView {
    ComposiDropTextView *_editor; // of the text field with the focus, in a popup
}

- (BOOL)hasPanel {
    return _element != nullptr && _element->view() == self;
}

- (BOOL)isFlipped {
    return YES;
}

- (BOOL)mouseDownCanMoveWindow {
    return NO;
}

/// The first level of a menu gives nothing to its content while the second one is open.
- (NSView *)hitTest:(NSPoint)point {
    NSView *hit = composi::ui::is_leaving(self) ? nil : [super hitTest:point];
    return hit != nil && composi::ui::OverlayElement::covers(self) ? self : hit;
}

- (BOOL)acceptsFirstResponder {
    return self.hasPanel;
}

/// The window of the app does not have the keys while a popup is open, and one click must close the popup.
- (BOOL)acceptsFirstMouse:(NSEvent *)__unused event {
    return YES;
}

/// Tab goes only to the content.
- (BOOL)canBecomeKeyView {
    return NO;
}

- (void)mouseDown:(NSEvent *)event {
    if (composi::ui::OverlayElement *front = composi::ui::OverlayElement::front(self.window)) {
        front->clicked([self.window convertPointToScreen:event.locationInWindow]);
    }
}

- (void)rightMouseDown:(NSEvent *)event {
    [self mouseDown:event];
}

- (void)scrollWheel:(NSEvent *)__unused event {
}

- (void)viewDidChangeBackingProperties {
    [super viewDidChangeBackingProperties];
    if (composi::ui::App *app = composi::ui::App::current(); app != nullptr && composi::ui::is_popup(self.window)) {
        app->update();
    }
}

- (id)windowWillReturnFieldEditor:(NSWindow *)__unused sender toObject:(id)client {
    return [ComposiDropTextView editorFor:client in:&_editor];
}

- (void)windowDidResignKey:(NSNotification *)__unused notification {
    if (!composi::ui::OverlayElement::covers(self)) { // or a popup in front of it has the keys now
        self.pointer = std::nullopt;
    }
}

- (BOOL)isAccessibilityElement {
    return self.hasPanel;
}

- (BOOL)isAccessibilityModal {
    return YES;
}

- (NSAccessibilityRole)accessibilityRole {
    return _element != nullptr ? _element->native_role() : NSAccessibilityUnknownRole;
}

- (NSRect)accessibilityFrame {
    return _element != nullptr ? _element->panel_on_screen() : NSZeroRect;
}

- (NSArray *)accessibilityChildren {
    return self.hasPanel && !composi::ui::OverlayElement::covers(self) ? composi::ui::accessibility_children(*_element, self) : @[];
}

- (id)accessibilityHitTest:(NSPoint)point {
    return composi::ui::accessibility_hit(self, point);
}

@end

namespace composi::ui {
namespace {

constexpr double kShadowSpace = 48; // around a panel in its popup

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

/// The windows that had the keys when one of their overlays opened or closed. The one in front gets them after the update.
NSHashTable<NSWindow *> *lost_keys() {
    static NSHashTable<NSWindow *> *const windows = [NSHashTable weakObjectsHashTable];
    return windows;
}

/// The screen with the start of the anchor, without the menu bar and the Dock.
NSRect free_space(NSWindow *owner,
                  NSRect anchor) {
    NSPoint const start = NSMakePoint(NSMinX(anchor), NSMaxY(anchor));
    NSScreen *found = owner.screen != nil ? owner.screen : NSScreen.mainScreen;
    for (NSScreen *screen in NSScreen.screens) {
        if (NSMouseInRect(
               start,
               screen.frame,
               NO)) {
            found = screen;
        }
    }
    return found.visibleFrame;
}

void fade(NSWindow *window,
          double from,
          double to,
          double duration) {
    window.alphaValue = from;
    [NSAnimationContext runAnimationGroup:^(NSAnimationContext *context) {
        context.duration = duration;
        context.timingFunction = [CAMediaTimingFunction functionWithName:kCAMediaTimingFunctionEaseOut];
        window.animator.alphaValue = to;
    }];
}

void close(ComposiPopup *popup) {
    [popup showInOwner:NO];
    [popup close];
}

void collect(layout::Element const &element,
             std::vector<std::pair<OverlayElement *, NSView *>> &found) {
    for (layout::Element *child : element.children()) {
        if (auto *overlay = dynamic_cast<OverlayElement *>(child)) {
            found.emplace_back(overlay, static_cast<AnchorElement const &>(element).view());
        }
        collect(*child, found);
    }
}

} // namespace

OverlayElement::OverlayElement(OverlayKind kind)
    : kind_(kind),
      view_([[ComposiOverlayView alloc] initWithFrame:NSZeroRect]),
      cover_(view_) {
    static std::size_t count = 0;
    number_ = ++count;
    view_.wantsLayer = YES;
    view_.focusRingType = NSFocusRingTypeNone;
    view_.element = this;
    if (kind == OverlayKind::Dialog) {
        view_.layer.backgroundColor = [NSColor colorWithWhite:0 alpha:0.3].CGColor;
    } else {
        cover_ = [[ComposiOverlayView alloc] initWithFrame:NSZeroRect];
        cover_.wantsLayer = YES;
        cover_.element = this;
        [view_ followPointer:NSTrackingActiveAlways]; // a menu can be open in an app that is not active
    }
    elements().push_back(this);
}

OverlayElement::~OverlayElement() {
    ComposiPopup *popup = take_popup();
    std::erase(elements(), this);
    lost_focus().push_back({old_focus_});
    view_.element = nullptr;
    cover_.element = nullptr;
    if (popup != nil) {
        close(popup);
    }
    if (has_popup()) {
        [cover_ removeFromSuperview];
    }
    if (!is_leaving_) {
        [view_ removeFromSuperview]; // also if the overlay around it has a way out
    }
}

/// The popup gets no more events, and the caller must close it.
ComposiPopup *OverlayElement::take_popup() {
    if (has_keys(owner_)) {
        [lost_keys() addObject:owner_];
    }
    [popup_ disconnect];
    return std::exchange(popup_, nil);
}

/// The dark background only fades, and the panel in front of it also changes its size a little.
/// A menu opens at once, as in macOS.
void OverlayElement::animate_in_once() {
    if (!std::exchange(is_inserted, false) || is_menu() || !animated || !can_animate(view_)) {
        return;
    }
    AnimationOptions const options{
        .duration = 0.15,
        .curve = Curve::EaseOut,
    };
    if (popup_ != nil) {
        fade(
           popup_,
           0,
           1,
           options.duration); // a material shows the screen, so the window must fade and not a layer
    } else {
        animate_in(view_, {.animation = options});
    }
    if (NSView *panel = view_.subviews.firstObject) {
        animate_in(
           panel,
           {
               .opacity = 1,
               .scale = 0.95,
               .animation = options,
           });
    }
}

double OverlayElement::start_exit() {
    if (!animated) {
        return 0;
    }
    is_leaving_ = true;
    constexpr double kDuration = 0.12;
    if (ComposiPopup *popup = take_popup()) {
        fade(
           popup,
           popup.alphaValue,
           0,
           kDuration);
        dispatch_after(
           dispatch_time(DISPATCH_TIME_NOW, static_cast<std::int64_t>(kDuration * NSEC_PER_SEC)),
           dispatch_get_main_queue(),
           ^{
               close(popup);
           });
        return kDuration;
    }
    view_.layer.zPosition = 1e6; // the content behind it can get more layers during the way out
    animate_out(
       view_,
       {.animation = {
            .duration = kDuration,
            .curve = Curve::EaseOut,
        }});
    return kDuration;
}

NSView *OverlayElement::view() const {
    return view_;
}
NSView *OverlayElement::cover() const {
    return cover_;
}

std::vector<OverlayElement *> OverlayElement::find_all(layout::Element const &element) {
    std::vector<std::pair<OverlayElement *, NSView *>> found;
    collect(element, found);
    std::vector<OverlayElement *> overlays;
    for (auto const &[overlay, anchor] : found) {
        overlay->anchor_ = anchor;
        overlays.push_back(overlay);
    }
    std::ranges::sort(
       overlays,
       {},
       &OverlayElement::number_);
    return overlays;
}

void OverlayElement::hide_others(NSWindow *window,
                                 std::vector<OverlayElement *> const &shown) {
    for (OverlayElement *element : elements()) {
        if (element->owner_ != window || std::ranges::contains(shown, element)) {
            continue;
        }
        if (ComposiPopup *popup = element->take_popup()) {
            close(popup);
        }
        [element->cover_ removeFromSuperview];
        [element->view_ removeFromSuperview];
        element->owner_ = nil;
        element->has_focus_ = false; // it gets the focus again
    }
}

OverlayElement *OverlayElement::front(NSWindow *window) {
    NSWindow *owner = owner_of(window);
    for (auto it = elements().rbegin(); owner != nil && it != elements().rend(); ++it) {
        if ((*it)->owner_ == owner) {
            return *it;
        }
    }
    return nullptr;
}

NSWindow *OverlayElement::key_window(NSWindow *window) {
    OverlayElement const *overlay = front(window);
    return overlay != nullptr && overlay->popup_ != nil ? overlay->popup_ : owner_of(window);
}

bool OverlayElement::accepts_focus(NSResponder *responder) {
    // The editor of a text field comes after the field itself, so it needs no check.
    bool const editor = [responder isKindOfClass:NSTextView.class] && static_cast<NSTextView *>(responder).fieldEditor;
    if (editor || ![responder isKindOfClass:NSView.class]) {
        return true;
    }
    auto *view = static_cast<NSView *>(responder);
    auto const cover = std::ranges::find_if(
       elements().rbegin(),
       elements().rend(),
       [=](OverlayElement const *element) {
           return view.window != nil && element->view_.window == view.window;
       });
    return cover == elements().rend() || [view isDescendantOf:(*cover)->view_];
}

bool OverlayElement::is_in_menu(NSView *view) {
    return std::ranges::any_of(elements(), [=](OverlayElement const *element) {
        return element->is_menu() && [view isDescendantOf:element->view_];
    });
}

NSAccessibilityRole OverlayElement::native_role() const {
    return is_menu() ? NSAccessibilityMenuRole : kind_ == OverlayKind::Popover ? NSAccessibilityPopoverRole
                                                                               : NSAccessibilitySheetRole;
}

bool OverlayElement::covers(NSView *view) {
    OverlayElement const *overlay = front(view.window);
    return overlay != nullptr && ![view isDescendantOf:overlay->view_];
}

void OverlayElement::give_back_focus(NSView *view) {
    lost_focus().push_back({view});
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
        // A menu opens from an action of the user, but a popover in the background must not take the keys.
        if (element->is_menu() || has_keys(element->owner_)) {
            [lost_keys() addObject:element->owner_];
        }
    }
    for (NSWindow *owner in lost_keys().allObjects) {
        if (owner.visible) {
            [key_window(owner) makeKeyWindow];
        }
    }
    [lost_keys() removeAllObjects];
}

bool OverlayElement::escape(NSWindow *window) {
    OverlayElement const *overlay = front(window);
    if (overlay == nullptr || overlay->kind_ == OverlayKind::Dialog) {
        return false;
    }
    overlay->dismiss();
    return true;
}

void OverlayElement::close_menus(NSWindow *window) {
    NSWindow *owner = owner_of(window);
    auto const all = elements(); // a copy, because an action of the app can run
    for (OverlayElement const *element : all) {
        if (std::ranges::contains(elements(), element) && element->is_menu() && owner != nil && element->owner_ == owner) {
            element->dismiss();
        }
    }
}

/// The y of the screen goes up.
NSRect OverlayElement::panel_on_screen() const {
    layout::Rect const &panel = children()[0]->frame();
    return NSMakeRect(
       NSMinX(space_) + panel.origin.x,
       NSMaxY(space_) - panel.origin.y - panel.size.height,
       panel.size.width,
       panel.size.height);
}

/// A click outside of a menu also closes the menus behind it, up to the one that has the click.
void OverlayElement::clicked(NSPoint on_screen) {
    if (kind_ == OverlayKind::Dialog || has_in_panel(on_screen)) {
        return;
    }
    dismiss();
    if (kind_ != OverlayKind::SubMenu) {
        return;
    }
    auto const self = std::ranges::find(elements(), this);
    for (auto it = std::make_reverse_iterator(self); it != elements().rend(); ++it) {
        OverlayElement const &behind = **it;
        if (behind.owner_ != owner_) {
            continue;
        }
        if (!behind.is_menu() || behind.has_in_panel(on_screen)) {
            return;
        }
        behind.dismiss();
        if (behind.kind_ == OverlayKind::Menu) {
            return; // the first level
        }
    }
}

void OverlayElement::update_layout(NSWindow *window) {
    owner_ = window;
    NSRect const part = anchor_point ? NSMakeRect(anchor_point->x, anchor_point->y, 0, 0) : anchor_.bounds;
    NSRect const anchor = [anchor_.window convertRectToScreen:[anchor_ convertRect:part toView:nil]];
    NSView *content = window.contentView;
    space_ = has_popup() ? free_space(window, anchor) : [window convertRectToScreen:[content convertRect:content.bounds toView:nil]];
    anchor_frame_ = {
        {NSMinX(anchor) - NSMinX(space_), NSMaxY(space_) - NSMaxY(anchor)},
        {anchor.size.width, anchor.size.height},
    };
    place({}, {space_.size.width, space_.size.height});
    if (!has_popup()) {
        return;
    }
    if (popup_ == nil) {
        popup_ = [[ComposiPopup alloc] initWithOwner:window content:view_];
    }
    NSRect const frame = NSIntegralRect(NSInsetRect(
       panel_on_screen(),
       -kShadowSpace,
       -kShadowSpace));
    origin_ = {NSMinX(space_) - NSMinX(frame), NSMaxY(frame) - NSMaxY(space_)};
    if (!NSEqualRects(popup_.frame, frame)) {
        [popup_ setFrame:frame display:NO];
    }
}

void OverlayElement::show_popups(NSWindow *window) {
    bool const had_keys = has_keys(window);
    for (auto it = elements().begin(); it != elements().end(); ++it) {
        OverlayElement const &overlay = **it;
        if (overlay.owner_ != window || overlay.popup_ == nil) {
            continue;
        }
        bool const behind_dialog = std::any_of(
           it,
           elements().end(),
           [=](OverlayElement const *later) {
               return later->owner_ == window && !later->has_popup();
           });
        bool const shown = window.visible && !behind_dialog;
        if (shown == (overlay.popup_.parentWindow != nil)) {
            continue;
        }
        [overlay.popup_ showInOwner:shown];
        if (shown) { // it can appear below the pointer
            NSPoint const pointer = overlay.popup_.mouseLocationOutsideOfEventStream;
            overlay.view_.pointer = NSPointInRect(pointer, overlay.view_.frame) ? std::optional(pointer) : std::nullopt;
        }
        if (had_keys) {
            [lost_keys() addObject:window];
        }
    }
}

void OverlayElement::report_hover(NSWindow *window) {
    for (OverlayElement const *element : elements()) {
        if (element->popup_ != nil && element->owner_ == window) {
            [element->view_ reportHover];
        }
    }
}

void OverlayElement::place_children(layout::Proposal,
                                    layout::Size size) {
    place_panel(
       kind_,
       *children()[0],
       anchor_frame_,
       size);
}

namespace {

struct OverlayNode : layout::LayoutNode {
    OverlayKind kind;
    std::function<void(bool)> write;
    std::optional<layout::Point> at;
    NodeBuilder content;
    bool animated;

    OverlayNode(OverlayKind k,
                std::function<void(bool)> w,
                std::optional<layout::Point> p,
                NodeBuilder c,
                bool a)
        : kind(k),
          write(std::move(w)),
          at(p),
          content(std::move(c)),
          animated(a) {}

    NodeList build_content() const override {
        return overlay_panel(kind, content);
    }
    std::size_t identity_salt() const override {
        return content.identity() ^ static_cast<std::size_t>(kind);
    }
    std::unique_ptr<layout::Element> make_element() const override {
        return std::make_unique<OverlayElement>(kind);
    }
    void update(layout::Element &element) const override {
        auto &overlay = static_cast<OverlayElement &>(element);
        overlay.dismiss = [write = write] {
            write(false);
        };
        overlay.anchor_point = at;
        overlay.animated = animated;
    }
};

struct AnchorNode : layout::WrapperNode {
    NodePtr overlay; // null while it is closed
    AnchorNode(NodePtr node,
               NodePtr o)
        : WrapperNode(std::move(node)),
          overlay(std::move(o)) {}
    NodeList build_content() const override {
        return overlay ? NodeList{wrapped, overlay} : NodeList{wrapped};
    }
    std::unique_ptr<layout::Element> make_element() const override {
        return std::make_unique<AnchorElement>();
    }
};

} // namespace

Chain present(Chain chain,
              OverlayKind kind,
              StateFlag open,
              NodeBuilder content,
              std::function<std::optional<layout::Point>()> at,
              bool animated) {
    return component_around(std::move(chain), [=](NodePtr const &wrapped) {
        NodePtr overlay = open.read() ? std::make_shared<OverlayNode>(kind, open.write, at ? at() : std::nullopt, content, animated) : nullptr;
        BuildContext::emit(std::make_shared<AnchorNode>(wrapped, std::move(overlay)));
    });
}

} // namespace composi::ui

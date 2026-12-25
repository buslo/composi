#include "click.hpp"

#include "accessibility.hpp"
#include "drag_drop.hpp"
#include "text.hpp"

#include <functional>
#include <string>
#include <utility>

@interface ComposiClickView : NSView
@property(nonatomic) composi::ui::ClickElement *element; // null after the element is gone
@property(nonatomic) BOOL enabled;
@end

@implementation ComposiClickView {
    BOOL _pressed;
}

- (BOOL)isFlipped {
    return YES;
}

- (void)click {
    if (_element != nullptr) {
        _element->activate();
    }
}

- (void)setEnabled:(BOOL)enabled {
    _enabled = enabled;
    _pressed = _pressed && enabled;
    [self fade]; // no report, because this runs during an update
}

- (void)fade {
    bool const drawn = _element != nullptr && _element->draws_press();
    self.alphaValue = drawn ? 1 : !_enabled ? 0.4
                               : _pressed   ? 0.6
                                            : 1;
}

- (void)showPressed:(BOOL)pressed {
    _pressed = pressed;
    [self fade];
    if (_element != nullptr) {
        _element->report_press(pressed);
    }
}

- (BOOL)contains:(NSEvent *)event {
    return NSPointInRect([self convertPoint:event.locationInWindow fromView:nil], self.bounds);
}

- (void)mouseDown:(NSEvent *)event {
    if ((event.modifierFlags & NSEventModifierFlagControl) != 0) {
        [super mouseDown:event]; // for a ContextMenu around this view
        return;
    }
    [self showPressed:_enabled];
}

- (void)mouseDragged:(NSEvent *)event {
    [super mouseDragged:event]; // for a Draggable around this view
    [self showPressed:_enabled && !composi::ui::DragSession::is_active() && [self contains:event]];
}

- (void)mouseUp:(NSEvent *)event {
    BOOL const click = _pressed && [self contains:event];
    [self showPressed:NO];
    if (click) {
        [self click];
    }
}

- (void)keyDown:(NSEvent *)event {
    if ([event.characters isEqualToString:@" "] || [event.characters isEqualToString:@"\r"]) {
        [self click];
        return;
    }
    [super keyDown:event];
}

/// A drag that starts on a button does not move the window. This matters below a hidden title bar.
- (BOOL)mouseDownCanMoveWindow {
    return NO;
}

/// Tab gives the focus, and a click does not, as for a system button.
- (BOOL)acceptsFirstResponder {
    return _enabled && NSApp.currentEvent.type != NSEventTypeLeftMouseDown;
}

/// Tab stops at a button only if the user turned on "Keyboard navigation" in the system settings.
- (BOOL)canBecomeKeyView {
    return NSApp.fullKeyboardAccessEnabled && [super canBecomeKeyView];
}

- (void)drawFocusRingMask {
    [[NSBezierPath bezierPathWithRoundedRect:self.bounds xRadius:6 yRadius:6] fill];
}

- (NSRect)focusRingMaskBounds {
    return self.bounds;
}

/// With an Accessibility around it, that one is the element.
- (BOOL)isAccessibilityElement {
    return !composi::ui::is_in_role(self);
}

- (BOOL)isAccessibilityEnabled {
    return _enabled;
}

- (NSAccessibilityRole)accessibilityRole {
    return NSAccessibilityButtonRole;
}

- (NSString *)accessibilityLabel {
    if (_element == nullptr) {
        return @"";
    }
    std::string const text = _element->label.empty() ? composi::ui::accessibility_text(*_element) : _element->label;
    return composi::ui::native_string(text.empty() ? _element->title : text);
}

- (NSString *)accessibilityHelp {
    return _element != nullptr && !_element->hint.empty() ? composi::ui::native_string(_element->hint) : nil;
}

/// The label has the texts already.
- (NSArray *)accessibilityChildren {
    return _element != nullptr ? composi::ui::accessibility_children(*_element, self, true) : @[];
}

- (id)accessibilityHitTest:(NSPoint)point {
    return composi::ui::accessibility_hit(self, point);
}

- (BOOL)accessibilityPerformPress {
    [self click];
    return YES;
}

@end

namespace composi::ui {

ClickElement::ClickElement()
    : view_([[ComposiClickView alloc] initWithFrame:NSZeroRect]) {
    view_.wantsLayer = YES;
    view_.element = this;
    view_.enabled = YES;
}

ClickElement::~ClickElement() {
    view_.element = nullptr;
    detach(view_);
}

void ClickElement::report_press(bool pressed) const {
    if (report_) {
        report_(pressed);
    }
}

void ClickElement::set(std::function<void()> action,
                       bool enabled,
                       std::function<void(bool)> report) {
    action_ = std::move(action);
    report_ = std::move(report);
    enabled_ = enabled;
    if (view_.enabled != enabled) {
        view_.enabled = enabled;
    }
}

bool ClickElement::activate() {
    if (!enabled_) {
        return false;
    }
    std::function<void()> const action = action_; // a copy, because the action can replace the original
    if (action) {
        action();
    }
    return true;
}

NSView *ClickElement::view() const {
    return view_;
}
CALayer *ClickElement::layer() const {
    return view_.layer;
}

} // namespace composi::ui

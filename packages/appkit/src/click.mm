#include "click.hpp"

#include "text.hpp"

#include <functional>
#include <string>
#include <utility>

@interface ComposeClickView : NSView
@property(nonatomic) compose::appkit::ClickElement *element; // null after the element is gone
@property(nonatomic) BOOL enabled;
@end

namespace {

/// Joins the texts below an element, for VoiceOver.
void append_text(compose::layout::Element const &element, std::string &label) {
    if (auto const *text = dynamic_cast<compose::appkit::TextElement const *>(&element); text != nullptr && text->is_visible()) {
        label += (label.empty() ? "" : " ") + text->text();
    }
    for (auto const *child : element.children()) {
        append_text(*child, label);
    }
}

} // namespace

@implementation ComposeClickView {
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
    [self showPressed:_pressed && enabled];
}

- (void)showPressed:(BOOL)pressed {
    _pressed = pressed;
    self.alphaValue = !_enabled ? 0.4 : pressed ? 0.6 : 1;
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
    [self showPressed:_enabled && [self contains:event]];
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

- (BOOL)isAccessibilityElement {
    return YES;
}

- (BOOL)isAccessibilityEnabled {
    return _enabled;
}

- (NSAccessibilityRole)accessibilityRole {
    return NSAccessibilityButtonRole;
}

- (NSString *)accessibilityLabel {
    std::string label;
    if (_element != nullptr) {
        append_text(*_element, label);
        label = label.empty() ? _element->label : label;
    }
    return @(label.c_str());
}

- (BOOL)accessibilityPerformPress {
    [self click];
    return YES;
}

@end

namespace compose::appkit {

ClickElement::ClickElement() : view_([[ComposeClickView alloc] initWithFrame:NSZeroRect]) {
    view_.wantsLayer = YES;
    view_.element = this;
    view_.enabled = YES;
}

ClickElement::~ClickElement() {
    view_.element = nullptr;
    [view_ removeFromSuperview];
}

void ClickElement::set(std::function<void()> action, bool enabled) {
    action_ = std::move(action);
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

NSView *ClickElement::view() const { return view_; }
CALayer *ClickElement::layer() const { return view_.layer; }

} // namespace compose::appkit

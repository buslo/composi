#include "input.hpp"

#include "accessibility.hpp"
#include "composi/ui/platform/locals.hpp"
#include "drag_drop.hpp"
#include "pass_view.hpp"
#include "text.hpp"

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <utility>

@interface ComposiKeyView : NSView
@property(nonatomic) composi::ui::KeyElement *element; // null after the element is gone
@property(nonatomic, readonly) BOOL takesClicks;
@end

@implementation ComposiKeyView

- (BOOL)isFlipped {
    return YES;
}

- (BOOL)acceptsFirstResponder {
    if (_element == nullptr || !_element->enabled || _element->control == composi::ui::KeyFocus::Inside) {
        return NO;
    }
    return !_element->control || NSApp.currentEvent.type != NSEventTypeLeftMouseDown;
}

- (BOOL)canBecomeKeyView {
    return (_element != nullptr && (!_element->control || NSApp.fullKeyboardAccessEnabled)) && [super canBecomeKeyView];
}

/// True for an OnKey of the app, and false for the keys of a control.
- (BOOL)takesClicks {
    return _element != nullptr && _element->enabled && !_element->control;
}

/// In a menu, VoiceOver follows the highlight.
- (id)accessibilityFocusedUIElement {
    id const item = _element != nullptr ? composi::ui::highlighted_item(*_element) : nil;
    return item != nil ? item : [super accessibilityFocusedUIElement];
}

- (void)drawFocusRingMask {
    [[NSBezierPath bezierPathWithRoundedRect:self.bounds xRadius:6 yRadius:6] fill];
}

- (NSRect)focusRingMaskBounds {
    return self.bounds;
}

- (void)keyDown:(NSEvent *)event {
    if (_element != nullptr && _element->enabled) {
        auto const action = _element->action; // a copy, because the action can replace the original
        if (action && action(composi::ui::key_press(event))) {
            return;
        }
    }
    [super keyDown:event];
}

@end

@interface ComposiDragSourceView : NSView
@property(nonatomic) composi::ui::DragElement *element; // null after the element is gone
@end

@implementation ComposiDragSourceView {
    BOOL _dragging;
    NSPoint _origin; // the top left corner in the window, at the press
    NSPoint _start;
    NSWindow *_held; // its cursor rects are off
}

/// The Cursor around this view stays during the drag, also when the pointer leaves the view.
/// AppKit looks only at the enter and the exit of its cursor rects, and it misses them for a view that moves with the drag.
- (void)holdCursor {
    [self releaseCursor];
    if (NSCursor *cursor = [ComposiPassView pointerAround:self]) {
        _held = self.window;
        [_held disableCursorRects];
        [cursor set];
    }
}

- (void)releaseCursor {
    NSWindow *window = std::exchange(_held, nil);
    if (window == nil) {
        return;
    }
    [window enableCursorRects];
    [window resetCursorRects];
    NSView *content = window.contentView;
    NSView *hit = [content hitTest:[content.superview convertPoint:window.mouseLocationOutsideOfEventStream fromView:nil]];
    NSCursor *cursor = [ComposiPassView pointerAround:hit];
    [cursor != nil ? cursor : [hit isKindOfClass:NSText.class] ? NSCursor.IBeamCursor
                                                               : NSCursor.arrowCursor set];
}

- (void)viewWillMoveToWindow:(NSWindow *)window {
    [super viewWillMoveToWindow:window];
    if (window != _held) {
        [self releaseCursor]; // the view goes away during the drag
    }
}

- (BOOL)isFlipped {
    return YES;
}

- (BOOL)mouseDownCanMoveWindow {
    return NO;
}

- (void)report:(composi::ui::DragPhase)phase event:(NSEvent *)event {
    if (_element == nullptr || !_element->enabled) {
        _dragging = NO;
        return;
    }
    // The y of a window goes up.
    NSPoint const at = NSMakePoint(
       event.locationInWindow.x - _origin.x,
       _origin.y - event.locationInWindow.y);
    if (phase == composi::ui::DragPhase::Begin) {
        _start = at;
    }
    auto const action = _element->action; // a copy, because the action can replace the original
    if (action) {
        action({
            phase,
            {at.x, at.y},
            {_start.x, _start.y},
            {self.bounds.size.width, self.bounds.size.height},
            (event.modifierFlags & NSEventModifierFlagCommand) != 0,
            (event.modifierFlags & NSEventModifierFlagShift) != 0,
            static_cast<int>(event.clickCount),
        });
    }
}

- (void)mouseDown:(NSEvent *)event {
    if ((event.modifierFlags & NSEventModifierFlagControl) != 0) {
        [super mouseDown:event]; // for a ContextMenu around this view
        return;
    }
    // AppKit gives the focus only to the view of the click, and an OnKey can be around this one.
    for (NSView *view = self.superview; view != nil; view = view.superview) {
        if ([view isKindOfClass:ComposiKeyView.class] && static_cast<ComposiKeyView *>(view).takesClicks) {
            [self.window makeFirstResponder:view];
            break;
        }
    }
    [self holdCursor];
    _dragging = YES;
    _origin = [self convertPoint:NSZeroPoint toView:nil];
    [self report:composi::ui::DragPhase::Begin event:event];
}

- (void)mouseDragged:(NSEvent *)event {
    if (composi::ui::DragSession::is_active()) {
        [self releaseCursor]; // a Draggable takes the rest of the press
    }
    if (_dragging) {
        [self report:composi::ui::DragPhase::Move event:event];
    }
}

- (void)mouseUp:(NSEvent *)event {
    if (_dragging) {
        [self report:composi::ui::DragPhase::End event:event];
        _dragging = NO;
    }
    [self releaseCursor];
}

@end

namespace composi::ui {
namespace {

struct NamedKey {
    char const *name;
    unichar code;
};

constexpr std::array kNamedKeys{
    NamedKey{kReturnKey, NSCarriageReturnCharacter},
    NamedKey{kReturnKey, NSEnterCharacter}, // of the number pad
    NamedKey{kEscapeKey, 0x1b},
    NamedKey{kTabKey, NSTabCharacter},
    NamedKey{kTabKey, NSBackTabCharacter}, // with shift
    NamedKey{kSpaceKey, ' '},
    NamedKey{kBackspaceKey, NSDeleteCharacter},
    NamedKey{kDeleteKey, NSDeleteFunctionKey},
    NamedKey{kLeftKey, NSLeftArrowFunctionKey},
    NamedKey{kRightKey, NSRightArrowFunctionKey},
    NamedKey{kUpKey, NSUpArrowFunctionKey},
    NamedKey{kDownKey, NSDownArrowFunctionKey},
    NamedKey{kHomeKey, NSHomeFunctionKey},
    NamedKey{kEndKey, NSEndFunctionKey},
    NamedKey{kPageUpKey, NSPageUpFunctionKey},
    NamedKey{kPageDownKey, NSPageDownFunctionKey},
};

template <class Element, class Action>
struct InputNode : layout::WrapperNode {
    Action action;
    InputNode(NodePtr node,
              Action a)
        : WrapperNode(std::move(node)),
          action(std::move(a)) {}
    std::unique_ptr<layout::Element> make_element() const override {
        return std::make_unique<Element>();
    }
    void update(layout::Element &element) const override {
        auto &input = static_cast<Element &>(element);
        input.action = action;
        input.enabled = !is_disabled.current();
    }
};

} // namespace

KeyPress key_press(NSEvent *event) {
    NSString *text = event.charactersIgnoringModifiers.lowercaseString;
    std::string key = text.length > 0 ? text.UTF8String : "";
    if (text.length == 1) {
        for (NamedKey const &named : kNamedKeys) {
            if (named.code == [text characterAtIndex:0]) {
                key = named.name;
            }
        }
    }
    NSEventModifierFlags const flags = event.modifierFlags;
    return {
        std::move(key),
        (flags & NSEventModifierFlagCommand) != 0,
        (flags & NSEventModifierFlagShift) != 0,
        (flags & NSEventModifierFlagOption) != 0,
        (flags & NSEventModifierFlagControl) != 0,
    };
}

NSString *native_key(std::string const &key) {
    for (NamedKey const &named : kNamedKeys) {
        if (named.name == key) {
            return [NSString stringWithCharacters:&named.code length:1];
        }
    }
    return native_string(key);
}

DragElement::DragElement()
    : view_([[ComposiDragSourceView alloc] initWithFrame:NSZeroRect]) {
    view_.wantsLayer = YES;
    view_.element = this;
}

DragElement::~DragElement() {
    view_.element = nullptr;
    detach(view_);
}

NSView *DragElement::view() const {
    return view_;
}
CALayer *DragElement::layer() const {
    return view_.layer;
}

KeyElement::KeyElement()
    : view_([[ComposiKeyView alloc] initWithFrame:NSZeroRect]) {
    view_.wantsLayer = YES;
    view_.focusRingType = NSFocusRingTypeNone;
    view_.element = this;
}

KeyElement::~KeyElement() {
    view_.element = nullptr;
    detach(view_);
}

NSView *KeyElement::view() const {
    return view_;
}
CALayer *KeyElement::layer() const {
    return view_.layer;
}

namespace {

struct ControlKeysNode : InputNode<KeyElement, std::function<bool(KeyPress const &)>> {
    KeyFocus focus;
    ControlKeysNode(NodePtr node,
                    KeyFocus f,
                    std::function<bool(KeyPress const &)> a)
        : InputNode(
             std::move(node),
             std::move(a)),
          focus(f) {}
    void update(layout::Element &element) const override {
        InputNode::update(element);
        auto &keys = static_cast<KeyElement &>(element);
        keys.control = focus;
        keys.view().focusRingType = NSFocusRingTypeDefault;
    }
};

} // namespace

Chain control_keys(Chain chain,
                   KeyFocus focus,
                   std::function<bool(KeyPress const &)> action) {
    return Chain{std::make_shared<ControlKeysNode>(
       std::move(chain).release(),
       focus,
       std::move(action))};
}

Chain operator|(Chain chain,
                OnDrag on_drag) {
    return Chain{std::make_shared<InputNode<DragElement, std::function<void(Drag const &)>>>(
       std::move(chain).release(),
       std::move(on_drag.action))};
}
Chain operator|(Chain chain,
                OnKey on_key) {
    return Chain{std::make_shared<InputNode<KeyElement, std::function<bool(KeyPress const &)>>>(
       std::move(chain).release(),
       std::move(on_key.action))};
}

} // namespace composi::ui

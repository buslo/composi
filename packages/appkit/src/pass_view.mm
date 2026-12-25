#include "pass_view.hpp"

#include <functional>

@implementation ComposiPassView

- (instancetype)initWithFrame:(NSRect)frame {
    self = [super initWithFrame:frame];
    self.wantsLayer = YES;
    return self;
}

- (BOOL)isFlipped {
    return YES;
}

- (NSView *)hitTest:(NSPoint)point {
    NSView *hit = [super hitTest:point];
    return hit == self && !_catches ? nil : hit;
}

- (BOOL)clickAt:(NSEvent *)event {
    std::function<void(composi::layout::Point)> const action = _secondaryClick; // a copy, because the action can replace the original
    if (action) {
        NSPoint const at = [self convertPoint:event.locationInWindow fromView:nil];
        action({at.x, at.y});
    }
    return static_cast<bool>(action);
}

- (void)rightMouseDown:(NSEvent *)event {
    if (![self clickAt:event]) {
        [super rightMouseDown:event];
    }
}

- (void)mouseDown:(NSEvent *)event {
    if ((event.modifierFlags & NSEventModifierFlagControl) == 0 || ![self clickAt:event]) {
        [super mouseDown:event];
    }
}

+ (NSCursor *)pointerAround:(NSView *)view {
    for (; view != nil; view = view.superview) {
        if ([view isKindOfClass:ComposiPassView.class] && static_cast<ComposiPassView *>(view).pointer != nil) {
            return static_cast<ComposiPassView *>(view).pointer;
        }
    }
    return nil;
}

- (void)setPointer:(NSCursor *)pointer {
    if (_pointer == pointer) {
        return; // each update comes here, and new cursor rects during a drag confuse AppKit
    }
    _pointer = pointer;
    [self.window invalidateCursorRectsForView:self];
}

- (void)resetCursorRects {
    if (_pointer != nil) {
        [self addCursorRect:self.bounds cursor:_pointer];
    }
}

@end

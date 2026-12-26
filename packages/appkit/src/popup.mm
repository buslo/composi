#include "popup.hpp"

#include "app.hpp"
#include "focus.hpp"
#include "presentation.hpp"

@implementation ComposiPopup

- (instancetype)initWithOwner:(NSWindow *)owner content:(NSView<NSWindowDelegate> *)content {
    // A menu can open in an app that is not active, for example with a right click.
    NSWindowStyleMask const style = NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel;
    self = [super initWithContentRect:NSMakeRect(
                                         0,
                                         0,
                                         1,
                                         1)
                            styleMask:style
                              backing:NSBackingStoreBuffered
                                defer:NO];
    _owner = owner;
    self.releasedWhenClosed = NO;
    self.hidesOnDeactivate = NO;
    self.animationBehavior = NSWindowAnimationBehaviorNone;
    self.opaque = NO;
    self.backgroundColor = NSColor.clearColor;
    self.hasShadow = NO; // the panel draws its own one
    self.autorecalculatesKeyViewLoop = YES;
    self.appearanceSource = owner;
    self.level = owner.level; // the panel of a SystemTray is in front of the other windows
    self.contentView = content;
    self.delegate = content;
    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(appResigned:) name:NSApplicationDidResignActiveNotification object:nil];
    return self;
}

- (BOOL)canBecomeKeyWindow {
    return _owner != nil && composi::ui::OverlayElement::key_window(_owner) == self;
}

- (BOOL)canBecomeMainWindow {
    return NO;
}

/// The layout keeps the panel on the screen, and its shadow can go over the edge.
- (NSRect)constrainFrameRect:(NSRect)frame toScreen:(NSScreen *)__unused screen {
    return frame;
}

- (void)showInOwner:(BOOL)shown {
    if (shown == (self.parentWindow != nil)) {
        return;
    }
    if (shown) {
        [_owner addChildWindow:self ordered:NSWindowAbove];
    } else {
        [self.parentWindow removeChildWindow:self];
        [self orderOut:nil];
    }
}

- (void)disconnect {
    _owner = nil;
    self.ignoresMouseEvents = YES;
}

/// Cmd-W closes the window of the app.
- (void)performClose:(id)sender {
    [_owner performClose:sender];
}

/// A menu closes when the user goes to another app.
- (void)appResigned:(NSNotification *)__unused notification {
    composi::ui::OverlayElement::close_menus(_owner);
}

/// A menu closes when the user goes to another window.
- (void)resignKeyWindow {
    [super resignKeyWindow];
    __weak ComposiPopup *popup = self;
    dispatch_async(dispatch_get_main_queue(), ^{ // the next key window is not known yet
        if (NSWindow *owner = popup.owner; owner != nil && !composi::ui::has_keys(owner)) {
            composi::ui::OverlayElement::close_menus(owner);
        }
    });
}

- (BOOL)makeFirstResponder:(NSResponder *)responder {
    if (!composi::ui::OverlayElement::accepts_focus(responder)) {
        return NO;
    }
    BOOL const accepted = [super makeFirstResponder:responder];
    composi::ui::App::focus_moved();
    return accepted;
}

@end

#pragma once

#import <AppKit/AppKit.h>

/// A window without a frame that shows a menu or a popover, so that it can go over the edge of the window of the app.
/// It is a child of that window, so it moves with it. It has the keys while it is in front, so that a text input in it works.
/// The window of the app stays the main window, and thus keeps its active look.
@interface ComposiPopup : NSPanel
@property(nonatomic, weak) NSWindow *owner; // nil after the overlay is gone

- (instancetype)initWithOwner:(NSWindow *)owner content:(NSView<NSWindowDelegate> *)content;

/// Shows or hides it, without a change of the key window.
- (void)showInOwner:(BOOL)shown;

/// Takes no more clicks and keys. It only shows its last picture until it closes.
- (void)disconnect;
@end

namespace composi::ui {

inline bool is_popup(NSWindow *window) {
    return [window isKindOfClass:ComposiPopup.class];
}

/// The window of the app that a popup belongs to. Another window is its own owner.
inline NSWindow *owner_of(NSWindow *window) {
    return is_popup(window) ? static_cast<ComposiPopup *>(window).owner : window;
}

/// True if a window, or a popup of it, gets the keys.
inline bool has_keys(NSWindow *owner) {
    return owner != nil && owner_of(NSApp.keyWindow) == owner;
}

} // namespace composi::ui

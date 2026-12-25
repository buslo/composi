#pragma once

#include "../src/app.hpp"
#include "../src/presentation.hpp"
#include "../src/window.hpp"

#include "composi/ui/run.hpp"
#include "composi/ui/widgets.hpp"

#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

/// A real window that is not on the screen, a click, and a bitmap.
namespace composi::ui {
inline constexpr Frame kWindow{
    .width = kInfinity,
    .height = kInfinity,
    .align = {Align::Start, Align::Start},
};

/// An app with one window of 200 x 100. The window does not show, because NSApp does not run.
struct Fixture {
    App app;
    explicit Fixture(NodeBuilder content)
        : app([content] {
              Window(
                 {
                     .width = 200,
                     .height = 100,
                 },
                 content);
          }) {
        [NSApplication sharedApplication];
        app.update();
        NSRect const screen = NSScreen.mainScreen.visibleFrame; // away from the edges, so that a popup has space
        [window() setFrameOrigin:NSMakePoint(
                                    std::round(NSMidX(screen)),
                                    std::round(NSMidY(screen)))];
        app.update();
        [window() displayIfNeeded];
    }
    NSWindow *window() {
        return app.windows().at(0)->window();
    }
    NSView *root() {
        return window().contentView;
    }
    /// The popup in front, or the window.
    NSWindow *front_window() {
        return OverlayElement::key_window(window());
    }
    NSView *front_root() {
        return front_window().contentView;
    }
    NSUInteger own_layers(NSView *view) const {
        return view.layer.sublayers.count - view.subviews.count;
    }
};

inline NSEvent *mouse(NSEventType type,
                      NSPoint point) {
    return [NSEvent mouseEventWithType:type location:point modifierFlags:0 timestamp:0 windowNumber:0 context:nil eventNumber:0 clickCount:1 pressure:1];
}

/// Clicks at a point from the top left corner, through the AppKit hit test.
inline void click(NSView *root,
                  NSPoint point) {
    NSView *target = [root hitTest:[root.superview convertPoint:point fromView:root]];
    NSPoint const in_window = [root convertPoint:point toView:nil];
    [target mouseDown:mouse(NSEventTypeLeftMouseDown, in_window)];
    [target mouseUp:mouse(NSEventTypeLeftMouseUp, in_window)];
}

/// The first view of a class below `view`, or nil.
template <class View>
View *find(NSView *view) {
    if ([view isKindOfClass:[View class]]) {
        return static_cast<View *>(view);
    }
    for (NSView *child in view.subviews) {
        if (View *found = find<View>(child)) {
            return found;
        }
    }
    return nil;
}

/// The nth view of a class with this name below `view`, or nil.
inline NSView *find_named(NSView *view,
                          char const *name,
                          int n = 0) {
    NSMutableArray<NSView *> *queue = [NSMutableArray arrayWithObject:view];
    while (queue.count > 0) { // depth first, in the order of the elements
        NSView *next = queue.firstObject;
        [queue removeObjectAtIndex:0];
        if ([next.className isEqualToString:@(name)] && n-- == 0) {
            return next;
        }
        [queue insertObjects:next.subviews
                   atIndexes:[NSIndexSet indexSetWithIndexesInRange:NSMakeRange(
                                                                       0,
                                                                       next.subviews.count)]];
    }
    return nil;
}

/// The nth button, or another element with an OnClick.
inline NSView *button(NSView *view,
                      int n = 0) {
    return find_named(
       view,
       "ComposiClickView",
       n);
}

/// Clicks the center of a view, through the AppKit hit test.
inline void click(NSView *root,
                  NSView *view) {
    NSRect const frame = [root convertRect:view.bounds fromView:view];
    click(root, NSMakePoint(NSMidX(frame), NSMidY(frame)));
}

inline NSEvent *key(NSString *text,
                    NSEventModifierFlags flags = 0) {
    return [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:flags timestamp:0 windowNumber:0 context:nil characters:text charactersIgnoringModifiers:text isARepeat:NO keyCode:0];
}

using Pixel = std::array<int, 3>;

/// Draws the layers into a bitmap, and reads one pixel from the top left corner.
struct Bitmap {
    static constexpr int kWidth = 200;
    static constexpr int kHeight = 100;
    std::vector<unsigned char> bytes = std::vector<unsigned char>(
       static_cast<std::size_t>(kWidth * kHeight * 4),
       255);

    explicit Bitmap(NSView *view) {
        CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        CGContextRef context = CGBitmapContextCreate(
           bytes.data(),
           kWidth,
           kHeight,
           8,
           static_cast<std::size_t>(kWidth) * 4,
           space,
           static_cast<CGBitmapInfo>(kCGImageAlphaPremultipliedLast));
        CGContextTranslateCTM(
           context,
           0,
           kHeight);
        CGContextScaleCTM(
           context,
           1,
           -1);
        [view.window displayIfNeeded];
        [CATransaction flush];
        [view.layer renderInContext:context];
        CGContextRelease(context);
        CGColorSpaceRelease(space);
    }
    Pixel at(int x,
             int y) const {
        auto const i = static_cast<std::size_t>((y * kWidth + x) * 4);
        return {
            bytes[i],
            bytes[i + 1],
            bytes[i + 2],
        };
    }
    /// The number of dark pixels in rows [from, to).
    int dark(int from,
             int to) const {
        int count = 0;
        for (int y = from; y < to; ++y) {
            for (int x = 0; x < kWidth; ++x) {
                count += at(x, y)[0] < 128 ? 1 : 0;
            }
        }
        return count;
    }
};

} // namespace composi::ui

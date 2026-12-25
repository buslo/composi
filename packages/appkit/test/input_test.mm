// OnDrag and OnKey.
#include "../src/input.hpp"
#include "fixture.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace composi::ui {
namespace {

/// The view that a press at a point goes to, from the top left corner.
NSView *hit(Fixture &f,
            NSPoint point) {
    return [f.root() hitTest:[f.root().superview convertPoint:point fromView:f.root()]];
}

NSEvent *mouse_at(Fixture &f,
                  NSEventType type,
                  NSPoint point) {
    return mouse(type, [f.root() convertPoint:point toView:nil]);
}

} // namespace

TEST(OnDrag, ReportsThePointsFromThePressToTheRelease) {
    State x{10.0};
    std::vector<Drag> drags;
    Fixture f([=, &drags] {
        Fill(Rectangle{}, {1, 0, 0})
           | Frame{40, 20}
           | OnDrag{[=, &drags](Drag const &drag) {
                 drags.push_back(drag);
                 x = 10 + drag.at.x - drag.start.x;
             }}
           | Padding{
               *x,
               30,
               0,
               0,
           }
           | kWindow;
    });
    NSView *view = hit(f, NSMakePoint(15, 35));
    [view mouseDown:mouse_at(
                       f,
                       NSEventTypeLeftMouseDown,
                       NSMakePoint(15, 35))];
    [view mouseDragged:mouse_at(
                          f,
                          NSEventTypeLeftMouseDragged,
                          NSMakePoint(35, 35))];
    f.app.update();
    EXPECT_EQ(view.frame.origin.x, 30);
    [view mouseUp:mouse_at(
                     f,
                     NSEventTypeLeftMouseUp,
                     NSMakePoint(115, 5))]; // the element moved, and the pointer is outside of it
    f.app.update();
    EXPECT_EQ(view.frame.origin.x, 110);

    ASSERT_EQ(drags.size(), 3u);
    EXPECT_EQ(drags[0].phase, DragPhase::Begin);
    EXPECT_EQ(drags[0].at, (Point{5, 5}));
    EXPECT_EQ(drags[0].size, (Size{40, 20}));
    EXPECT_EQ(drags[1].phase, DragPhase::Move);
    EXPECT_EQ(drags[1].at, (Point{25, 5}));
    EXPECT_EQ(drags[2].phase, DragPhase::End);
    EXPECT_EQ(drags[2].at, (Point{105, -25}));
    EXPECT_EQ(drags[2].start, (Point{5, 5}));
}

TEST(OnDrag, LeavesAButtonInsideAndStopsWhenDisabled) {
    State off{false};
    int drags = 0;
    int clicks = 0;
    Fixture f([=, &drags, &clicks] {
        Row([&clicks] {
            Button("a", [&clicks] {
                ++clicks;
            });
            Spacer();
        })
           | OnDrag{[&drags](Drag const &) {
                 ++drags;
             }}
           | Disabled{*off}
           | kWindow;
    });
    click(f.root(), NSMakePoint(10, 10));
    EXPECT_EQ(clicks, 1);
    EXPECT_EQ(drags, 0);
    click(f.root(), NSMakePoint(150, 10));
    EXPECT_EQ(drags, 2);
    off = true;
    f.app.update();
    click(f.root(), NSMakePoint(150, 10));
    EXPECT_EQ(drags, 2);
}

TEST(OnKey, TheNearestOneThatUsesTheKeyGetsIt) {
    std::vector<std::string> inner;
    std::vector<std::string> outer;
    Fixture f([&] {
        Spacer()
           | OnDrag{[](Drag const &) {}}
           | OnKey{[&](KeyPress const &press) {
                 inner.push_back(press.key);
                 return press.key == kLeftKey;
             }}
           | OnKey{[&](KeyPress const &press) {
                 outer.push_back(press.key);
                 return true;
             }};
    });
    click(f.root(), NSMakePoint(50, 50)); // the press on the drag view gives the focus to the OnKey around it
    NSResponder *focused = f.window().firstResponder;
    ASSERT_NE(focused, f.window());
    unichar const left = NSLeftArrowFunctionKey;
    [focused keyDown:key([NSString stringWithCharacters:&left length:1])];
    [focused keyDown:key(@"A", NSEventModifierFlagShift)];
    EXPECT_EQ(inner, (std::vector<std::string>{kLeftKey, "a"}));
    EXPECT_EQ(outer, (std::vector<std::string>{"a"}));
}

TEST(OnKey, ConvertsAnEvent) {
    EXPECT_EQ(key_press(key(@"\r")), (KeyPress{.key = kReturnKey}));
    EXPECT_EQ(
       key_press(key(@"S", NSEventModifierFlagCommand | NSEventModifierFlagShift)),
       (KeyPress{
           .key = "s",
           .command = true,
           .shift = true,
       }));
    EXPECT_EQ([native_key(kUpKey) characterAtIndex:0], NSUpArrowFunctionKey);
    EXPECT_STREQ(native_key("s").UTF8String, "s");
}

TEST(OnDrag, KeepsTheCursorUntilTheRelease) {
    State shown{true};
    Fixture f([=] {
        if (*shown) {
            Fill(
               Rectangle{},
               {})
               | Frame{9, 40}
               | OnDrag{[](Drag const &) {}}
               | Cursor{CursorShape::ResizeHorizontal}
               | kWindow;
        }
    });
    NSView *source = find_named(f.root(), "ComposiDragSourceView");
    [NSCursor.arrowCursor set];
    [source mouseDown:mouse(NSEventTypeLeftMouseDown, NSMakePoint(4, 90))];
    [source mouseDragged:mouse(NSEventTypeLeftMouseDragged, NSMakePoint(150, 90))];
    EXPECT_FALSE(f.window().areCursorRectsEnabled);
    EXPECT_EQ(NSCursor.currentCursor, NSCursor.resizeLeftRightCursor);
    [source mouseUp:mouse(NSEventTypeLeftMouseUp, NSMakePoint(150, 90))];
    EXPECT_TRUE(f.window().areCursorRectsEnabled);
    EXPECT_EQ(NSCursor.currentCursor, NSCursor.arrowCursor); // the real pointer is not on the view

    [source mouseDown:mouse(NSEventTypeLeftMouseDown, NSMakePoint(4, 90))];
    shown = false;
    f.app.update();
    EXPECT_TRUE(f.window().areCursorRectsEnabled);
}

} // namespace composi::ui

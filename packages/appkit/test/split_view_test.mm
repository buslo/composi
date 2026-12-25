// SplitView.
#include "fixture.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/effect.hpp"
#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

namespace composi::ui {
namespace {

/// Drags from one point to another, through the AppKit hit test.
void drag(Fixture &f,
          NSPoint from,
          NSPoint to) {
    NSView *target = [f.root() hitTest:[f.root().superview convertPoint:from fromView:f.root()]];
    [target mouseDown:mouse(NSEventTypeLeftMouseDown, [f.root() convertPoint:from toView:nil])];
    [target mouseDragged:mouse(NSEventTypeLeftMouseDragged, [f.root() convertPoint:to toView:nil])];
    [target mouseUp:mouse(NSEventTypeLeftMouseUp, [f.root() convertPoint:to toView:nil])];
    f.app.update();
}

/// A pane that fills its space, with a view.
void pane() {
    Fill(Rectangle{}, {1, 0, 0}) | OnClick{[] {}};
}

NSRect frame(Fixture &f,
             int n) {
    return [f.root() convertRect:button(f.root(), n).bounds fromView:button(f.root(), n)];
}

} // namespace

TEST(SplitView, ADragChangesTheLengthWithinTheLimits) {
    State width{60.0};
    Fixture f([=] {
        SplitView(
           width,
           {
               .min = 40,
               .max = 150,
               .min_rest = 80,
           },
           pane,
           pane);
    });
    EXPECT_TRUE(NSEqualRects(frame(f, 0), NSMakeRect(0, 0, 60, 100)));
    EXPECT_TRUE(NSEqualRects(frame(f, 1), NSMakeRect(61, 0, 139, 100)));

    drag(
       f,
       NSMakePoint(63, 50),
       NSMakePoint(83, 90)); // the handle is wider than the line
    EXPECT_EQ(*width, 80);
    EXPECT_EQ(frame(f, 1).origin.x, 81);
    drag(
       f,
       NSMakePoint(80, 50),
       NSMakePoint(199, 50));
    EXPECT_EQ(*width, 119); // 200 - 1 - 80
    drag(
       f,
       NSMakePoint(119, 50),
       NSMakePoint(-50, 50));
    EXPECT_EQ(*width, 40);
}

TEST(SplitView, SizesTheSecondPaneBelowTheFirst) {
    State height{30.0};
    Fixture f([=] {
        SplitView(
           height,
           {
               .axis = Axis::Vertical,
               .sized = Pane::Second,
               .min = 10,
               .min_rest = 20,
           },
           pane,
           pane);
    });
    EXPECT_TRUE(NSEqualRects(frame(f, 0), NSMakeRect(0, 0, 200, 69)));
    EXPECT_TRUE(NSEqualRects(frame(f, 1), NSMakeRect(0, 70, 200, 30)));
    drag(
       f,
       NSMakePoint(100, 69),
       NSMakePoint(100, 59));
    EXPECT_EQ(*height, 40);
}

TEST(SplitView, KeepsTheLengthWhileTheWindowIsSmall) {
    State width{150.0};
    Fixture f([=] {
        SplitView(
           width,
           {
               .min = 100,
               .min_rest = 40,
           },
           pane,
           pane);
    });
    [f.window() setContentSize:NSMakeSize(120, 100)];
    f.app.update();
    EXPECT_EQ(frame(f, 0).size.width, 79); // `min_rest` wins over `min`
    EXPECT_EQ(*width, 150);
    [f.window() setContentSize:NSMakeSize(200, 100)];
    f.app.update();
    EXPECT_EQ(frame(f, 0).size.width, 150);
}

TEST(SplitView, AHiddenPaneLeavesTheOtherOneAlone) {
    State width{60.0};
    State hidden{false};
    int starts = 0;
    Component const counted([&starts] {
        Effect([&starts] {
            ++starts;
        });
        pane();
    });
    Fixture f([=] {
        SplitView(
           width,
           {
               .min = 40,
               .hidden = *hidden,
           },
           pane,
           [=] {
               counted();
           });
    });
    NSView *rest = button(f.root(), 1);
    hidden = true;
    f.app.update();
    EXPECT_EQ(button(f.root()), rest); // the same view, and thus the same State
    EXPECT_TRUE(NSEqualRects(frame(f, 0), NSMakeRect(0, 0, 200, 100)));
    EXPECT_EQ(find_named(f.root(), "ComposiRoleView"), nil);
    hidden = false;
    f.app.update();
    EXPECT_EQ(button(f.root(), 1), rest);
    EXPECT_EQ(frame(f, 0).size.width, 60);
    EXPECT_EQ(starts, 1);
}

TEST(SplitView, VoiceOverMovesTheLine) {
    State width{60.0};
    Fixture f([=] {
        SplitView(
           width,
           {
               .min = 40,
               .min_rest = 80,
           },
           pane,
           pane);
    });
    NSView *line = find_named(f.root(), "ComposiRoleView");
    EXPECT_TRUE([line.accessibilityRole isEqualToString:NSAccessibilitySplitterRole]);
    [line accessibilityPerformIncrement];
    f.app.update();
    EXPECT_EQ(*width, 70);
}

TEST(SplitView, TheLineLeavesWithAHiddenPane) {
    State width{80.0};
    State hidden{false};
    Fixture f([=] {
        auto const white = [] {
            Fill(Rectangle{}, Color{1, 1, 1});
        };
        SplitView(
           width,
           {
               .min = 40,
               .hidden = *hidden,
               .line = Color{1, 0, 0},
           },
           white,
           white)
           | Frame{.width = 180}
           | Padding{10, 0};
    });
    EXPECT_EQ(Bitmap(f.root()).at(90, 50), (Pixel{255, 0, 0}));
    hidden = true;
    f.app.update();
    Bitmap const after(f.root());
    for (int const x : {8, 9, 10, 11, 90}) { // it does not cover what is next to the split view
        EXPECT_EQ(after.at(x, 50), (Pixel{255, 255, 255})) << x;
    }
}

} // namespace composi::ui

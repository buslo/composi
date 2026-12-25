// The place of the window buttons, and the events that move the window.
#include "../src/app.hpp"
#include "../src/window.hpp"
#include "fixture.hpp"

#include "composi/ui/run.hpp"
#include "composi/ui/widgets.hpp"

#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#import <objc/runtime.h>

#include <optional>
#include <string>

namespace composi::ui {
namespace {

int g_drags = 0;

/// Counts the drags of the window, because a real drag needs the pointer.
struct CountDrags {
    Method method = class_getInstanceMethod(NSWindow.class, @selector(performWindowDragWithEvent:));
    IMP original = method_setImplementation(
       method,
       imp_implementationWithBlock(^(NSWindow *, NSEvent *) {
           ++g_drags;
       }));
    CountDrags() {
        g_drags = 0;
    }
    ~CountDrags() {
        method_setImplementation(method, original);
    }
};

struct BarFixture {
    App app;
    explicit BarFixture(NodeBuilder content,
                        State<bool> bar = State<bool>{false})
        : app([=] {
              Window(
                 {
                     .width = 400,
                     .height = 300,
                     .title_bar = *bar,
                 },
                 content);
          }) {
        app.update();
    }
    NSWindow *window() {
        return app.windows().at(0)->window();
    }

    /// The frame of all three buttons, from the top left corner of the window.
    NSRect buttons() {
        NSRect all = NSZeroRect;
        for (NSWindowButton kind : {NSWindowCloseButton, NSWindowMiniaturizeButton, NSWindowZoomButton}) {
            NSButton *button = [window() standardWindowButton:kind];
            all = NSUnionRect(
               all,
               [window().contentView convertRect:[button convertRect:button.bounds toView:nil]
                                        fromView:nil]);
        }
        return all;
    }
    NSView *hit(double x,
                double y) {
        NSView *frame = window().contentView.superview;
        return [frame hitTest:[frame convertPoint:NSMakePoint(x, y) fromView:window().contentView]];
    }
};

} // namespace

TEST(WindowDragBox, PlacesTheButtons) {
    BarFixture f([] {
        Column([] {
            Spacer() | Frame{.height = 60};
            WindowDragBox({.window_buttons = Alignment{
                               Align::Center,
                               Align::Center,
                           }})
               | Frame{200, 80};
            Spacer();
        });
    });
    // The box is at 100, 60.
    EXPECT_NEAR(
       NSMidX(f.buttons()),
       200,
       1);
    EXPECT_NEAR(
       NSMidY(f.buttons()),
       100,
       1);
    double const width = f.buttons().size.width;

    [f.window() setContentSize:NSMakeSize(600, 400)];
    EXPECT_NEAR(
       NSMidX(f.buttons()),
       300,
       1);
    EXPECT_NEAR(
       NSMidY(f.buttons()),
       100,
       1);
    EXPECT_EQ(f.buttons().size.width, width);

    f.window().title = @"new";
    [NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.01]];
    EXPECT_NEAR(
       NSMidY(f.buttons()),
       100,
       1);
    EXPECT_EQ(
       f.hit(NSMinX(f.buttons()) + 7, 100),
       [f.window() standardWindowButton:NSWindowCloseButton]);
}

TEST(WindowDragBox, AtTheStartTheButtonsKeepTheirStandardDistance) {
    WindowButtons buttons;
    BarFixture f([&buttons] {
        Column([&buttons] {
            buttons = window_metrics.current().buttons;
            WindowDragBox() | Frame{.height = 48};
            Spacer();
        });
    });
    EXPECT_EQ(NSMinX(f.buttons()), 9);
    EXPECT_NEAR(
       NSMidY(f.buttons()),
       24,
       1);
    EXPECT_LE(NSMaxX(f.buttons()), buttons.width_at(Align::Start));
}

TEST(WindowDragBox, TheButtonsGoBackWithoutABox) {
    State box{true};
    State bar{false};
    BarFixture f(
       [=] {
           Column([=] {
               if (*box) {
                   WindowDragBox() | Frame{.height = 100};
               }
               Spacer();
           });
       },
       bar);
    EXPECT_NEAR(
       NSMidY(f.buttons()),
       50,
       1);
    box = false;
    f.app.update();
    EXPECT_EQ(NSMidY(f.buttons()), 16);
    box = true;
    f.app.update();
    EXPECT_NEAR(
       NSMidY(f.buttons()),
       50,
       1);
    bar = true;
    f.app.update();
    EXPECT_LT(NSMaxY(f.buttons()), 0); // above the content again
}

TEST(WindowDragBox, OnlyTheBoxMovesTheWindow) {
    CountDrags const count;
    std::string log;
    BarFixture f([&log] {
        Column([&log] {
            WindowDragBox([&log] {
                Text("x")
                   | Frame{50, 30}
                   | OnClick{[&log] {
                         log += "button ";
                     }};
            }) | Frame{.height = 100};
            Spacer();
        });
    });
    click(f.window().contentView, {350, 80});
    EXPECT_EQ(g_drags, 1);
    click(f.window().contentView, {200, 50});
    EXPECT_EQ(g_drags, 1);
    EXPECT_EQ(log, "button ");
    click(f.window().contentView, {200, 200});
    EXPECT_EQ(g_drags, 1);
    EXPECT_FALSE(f.window().contentView.mouseDownCanMoveWindow);
}

} // namespace composi::ui

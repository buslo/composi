// The scroll position, the clicks inside a scroll, and the animations.
#include "fixture.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <stdexcept>
#include <string>

namespace composi::ui {
namespace {

NSScrollView *scroll_view(Fixture &f) {
    return static_cast<NSScrollView *>(f.root().subviews[0]);
}
double offset(Fixture &f) {
    return scroll_view(f).contentView.bounds.origin.y;
}
void scroll_to(Fixture &f,
               double y) {
    [scroll_view(f).contentView scrollToPoint:NSMakePoint(0, y)];
}

/// A list of `count` lines, each 30 high, in a window of 200 x 100.
NodeBuilder lines(ScrollOptions options,
                  State<int> count) {
    return [=] {
        Scroll(options, [=] {
            for (int i = 0; i < *count; ++i) {
                Fill(Rectangle{}, {}) | Frame{.height = 30};
            }
        });
    };
}

void collect_animations(CALayer *layer,
                        std::string &found) {
    for (NSString *key in layer.animationKeys) {
        found += std::string(key.UTF8String) + " ";
    }
    for (CALayer *child in layer.sublayers) {
        collect_animations(child, found);
    }
}

} // namespace

TEST(Scroll, TheContentIsLongerThanTheWindow) {
    State count{10};
    Fixture f(lines({}, count));
    EXPECT_TRUE(NSEqualSizes(scroll_view(f).frame.size, NSMakeSize(200, 100)));
    EXPECT_TRUE(NSEqualSizes(scroll_view(f).documentView.frame.size, NSMakeSize(200, 300)));
    EXPECT_EQ(offset(f), 0);
}

TEST(Scroll, AnUpdateKeepsThePosition) {
    State count{10};
    Fixture f(lines({}, count));
    scroll_to(f, 80);
    count = 20;
    f.app.update();
    EXPECT_EQ(offset(f), 80);

    count = 4; // 120 high, so the largest offset is 20
    f.app.update();
    EXPECT_EQ(offset(f), 20);
}

TEST(Scroll, StaysAtTheEndOnlyWhileTheUserIsThere) {
    State count{2};
    Fixture f(lines({.start = Align::End}, count));
    CALayer *first = scroll_view(f).documentView.layer.sublayers[0];
    EXPECT_EQ(first.frame.origin.y, 40); // short content is at the bottom

    count = 10;
    f.app.update();
    EXPECT_EQ(offset(f), 200);
    [f.window() setContentSize:NSMakeSize(200, 60)];
    EXPECT_EQ(offset(f), 240);

    scroll_to(f, 50);
    count = 20;
    f.app.update();
    EXPECT_EQ(offset(f), 50);
}

TEST(Scroll, AWheelEventOnAButtonMovesTheContent) {
    Fixture f([] {
        Scroll([] {
            for (int i = 0; i < 10; ++i) {
                Fill(Rectangle{}, {})
                   | Frame{.height = 30}
                   | OnClick{[] {}};
            }
        });
    });
    NSView *button = [f.root() hitTest:[f.root().superview convertPoint:NSMakePoint(
                                                                           100,
                                                                           50)
                                                               fromView:f.root()]];
    ASSERT_STREQ(NSStringFromClass(button.class).UTF8String, "ComposiClickView");
    CGEventRef wheel = CGEventCreateScrollWheelEvent(
       nullptr,
       kCGScrollEventUnitPixel,
       1,
       -40);
    [button scrollWheel:[NSEvent eventWithCGEvent:wheel]];
    CFRelease(wheel);
    EXPECT_GT(offset(f), 0);
}

TEST(Scroll, AWheelEventGoesToTheScrollOfItsDirection) {
    auto const row = [] {
        Scroll({.axis = Axis::Horizontal}, [] {
            Fill(Rectangle{}, {}) | Frame{1000, 50};
        });
    };
    auto const column = [] {
        Scroll([] {
            Fill(Rectangle{}, {}) | Frame{50, 1000};
        }) | Frame{100, 100};
    };
    // A scroll takes some events only after a delay, so the test looks at the position a little later.
    auto const wheel = [](NSScrollView *view,
                          int x,
                          int y) {
        CGEventRef event = CGEventCreateScrollWheelEvent(
           nullptr,
           kCGScrollEventUnitPixel,
           2,
           -y,
           -x);
        [view scrollWheel:[NSEvent eventWithCGEvent:event]];
        CFRelease(event);
        CFRunLoopRunInMode(
           kCFRunLoopDefaultMode,
           0.02,
           false);
    };
    for (bool const row_inside : {true, false}) {
        Fixture f([=] {
            Scroll({.axis = row_inside ? Axis::Vertical : Axis::Horizontal}, [=] {
                if (row_inside) {
                    row();
                    Fill(Rectangle{}, {}) | Frame{.height = 1000};
                } else {
                    column();
                    Fill(Rectangle{}, {}) | Frame{1000, 50};
                }
            });
        });
        NSScrollView *outer = scroll_view(f);
        NSScrollView *inner = static_cast<NSScrollView *>(outer.documentView.subviews[0]);
        NSPoint const down = NSMakePoint(0, 30);
        NSPoint const right = NSMakePoint(30, 0);
        wheel(
           inner,
           0,
           30);
        EXPECT_TRUE(NSEqualPoints((row_inside ? outer : inner).contentView.bounds.origin, down)) << row_inside;
        EXPECT_TRUE(NSEqualPoints((row_inside ? inner : outer).contentView.bounds.origin, NSZeroPoint)) << row_inside;
        wheel(
           inner,
           30,
           0);
        EXPECT_TRUE(NSEqualPoints((row_inside ? outer : inner).contentView.bounds.origin, down)) << row_inside;
        EXPECT_TRUE(NSEqualPoints((row_inside ? inner : outer).contentView.bounds.origin, right)) << row_inside;
    }
}

TEST(Scroll, AClickGoesToTheVisibleElement) {
    int clicked = -1;
    Fixture f([&clicked] {
        Scroll([&clicked] {
            for (int i = 0; i < 10; ++i) {
                Fill(Rectangle{}, {})
                   | Frame{.height = 30}
                   | OnClick{[&clicked, i] {
                         clicked = i;
                     }};
            }
        });
    });
    scroll_to(f, 90);
    click(f.root(), {100, 10});
    EXPECT_EQ(clicked, 3);
}

TEST(SafeAreaInset, TheContentCanLeaveTheBars) {
    State count{10};
    Fixture f([=] {
        Scroll([=] {
            for (int i = 0; i < *count; ++i) {
                Fill(Rectangle{}, {}) | Frame{.height = 30};
            }
        }) | SafeAreaInset{Edge::Top, [] {
                               Fill(Rectangle{}, {}) | Frame{.height = 20};
                           }}
           | SafeAreaInset{Edge::Bottom, [] {
                               Fill(Rectangle{}, {}) | Frame{.height = 10};
                           }}
           | SafeAreaInset{Edge::Bottom, [] {
                               Fill(Rectangle{}, {}) | Frame{.height = 15};
                           }}
           | SafeAreaInset{Edge::Top, 5};
    });
    EXPECT_TRUE(NSEqualSizes(scroll_view(f).frame.size, NSMakeSize(200, 100))); // also behind the bars
    EXPECT_EQ(offset(f), -25);
    EXPECT_TRUE(NSEqualRects(f.root().subviews[1].frame, NSMakeRect(0, 5, 200, 20)));
    EXPECT_TRUE(NSEqualRects(f.root().subviews[2].frame, NSMakeRect(0, 75, 200, 10)));
    EXPECT_TRUE(NSEqualRects(f.root().subviews[3].frame, NSMakeRect(0, 85, 200, 15)));

    // The largest offset puts the last line above the bars.
    NSClipView *clip = scroll_view(f).contentView;
    EXPECT_EQ([clip constrainBoundsRect:NSMakeRect(0, 1000, 200, 100)].origin.y, 300 + 25 - 100);

    count = 1; // short content does not scroll
    f.app.update();
    EXPECT_EQ(offset(f), -25);
    EXPECT_EQ([clip constrainBoundsRect:NSMakeRect(0, 1000, 200, 100)].origin.y, -25);
}

TEST(SafeAreaInset, ANewHeightKeepsTheEndThatTheUserSees) {
    State height{20};
    State start{Align::End};
    Fixture f([=] {
        Scroll({.start = *start}, [] {
            for (int i = 0; i < 10; ++i) {
                Fill(Rectangle{}, {}) | Frame{.height = 30};
            }
        }) | SafeAreaInset{*start == Align::End ? Edge::Bottom : Edge::Top, [=] {
                               Fill(
                                  Rectangle{},
                                  {})
                                  | Frame{.height = static_cast<double>(*height)};
                           }};
    });
    EXPECT_EQ(offset(f), 220);
    height = 50;
    f.app.update();
    EXPECT_EQ(offset(f), 250);
    scroll_to(f, 100);
    height = 20;
    f.app.update();
    EXPECT_EQ(offset(f), 100);

    start = Align::Start;
    f.app.update();
    scroll_to(f, -20);
    height = 50;
    f.app.update();
    EXPECT_EQ(offset(f), -50);
}

TEST(SafeAreaInset, TheBarBlocksTheListBehindIt) {
    int clicked = -1;
    Fixture f([&clicked] {
        Scroll([&clicked] {
            for (int i = 0; i < 10; ++i) {
                Fill(Rectangle{}, {})
                   | Frame{.height = 30}
                   | OnClick{[&clicked, i] {
                         clicked = i;
                     }};
            }
        }) | SafeAreaInset{Edge::Bottom, [] {
                               Text("bar") | Frame{.height = 30};
                           }}
           | SafeAreaInset{Edge::Top, 10};
    });
    click(f.root(), {10, 80});
    EXPECT_EQ(clicked, -1);
    click(f.root(), {10, 60});
    EXPECT_EQ(clicked, 1);
    scroll_to(f, 0);
    click(f.root(), {10, 5}); // empty space blocks nothing
    EXPECT_EQ(clicked, 0);
}

TEST(SafeAreaInset, NeedsAVerticalScroll) {
    EXPECT_THROW(Fixture([] {
                     Text("a") | SafeAreaInset{Edge::Top, 10};
                 }),
                 std::logic_error);
    EXPECT_THROW(Fixture([] {
                     Scroll({.axis = Axis::Horizontal}, [] {}) | SafeAreaInset{Edge::Top, 10};
                 }),
                 std::logic_error);
}

TEST(Animation, ANewTextAndANewSizeAppearAtOnce) {
    State text{"before"};
    Fixture f([=] {
        Text(*text);
    });
    std::string found;
    text = "after, and so long that it needs more than one line";
    f.app.update();
    [CATransaction flush];
    collect_animations(f.root().layer, found);
    [f.window() setContentSize:NSMakeSize(100, 100)];
    [CATransaction flush];
    collect_animations(f.root().layer, found);
    EXPECT_EQ(found, "");
}

} // namespace composi::ui

// The scroll position, the clicks inside a scroll, and the animations.
#include "fixture.hpp"

#include "compose/appkit/widgets.hpp"

#include "compose/reactive/state.hpp"

#include <gtest/gtest.h>

#include <string>

namespace compose::appkit {
namespace {

NSScrollView *scroll_view(Fixture &f) { return static_cast<NSScrollView *>(f.root().subviews[0]); }
double offset(Fixture &f) { return scroll_view(f).contentView.bounds.origin.y; }
void scroll_to(Fixture &f, double y) { [scroll_view(f).contentView scrollToPoint:NSMakePoint(0, y)]; }

/// A list of `count` lines, each 30 high, in a window of 200 x 100.
NodeBuilder lines(ScrollOptions options, State<int> count) {
    return [=] {
        Scroll(options, [=] {
            for (int i = 0; i < *count; ++i) {
                Fill(Rectangle{}, {}) | Frame{.height = 30};
            }
        });
    };
}

void collect_animations(CALayer *layer, std::string &found) {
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
                Fill(Rectangle{}, {}) | Frame{.height = 30} | OnClick{[] {}};
            }
        });
    });
    NSView *button = [f.root() hitTest:[f.root().superview convertPoint:NSMakePoint(100, 50) fromView:f.root()]];
    ASSERT_STREQ(NSStringFromClass(button.class).UTF8String, "ComposeClickView");
    CGEventRef wheel = CGEventCreateScrollWheelEvent(nullptr, kCGScrollEventUnitPixel, 1, -40);
    [button scrollWheel:[NSEvent eventWithCGEvent:wheel]];
    CFRelease(wheel);
    EXPECT_GT(offset(f), 0);
}

TEST(Scroll, AClickGoesToTheVisibleElement) {
    int clicked = -1;
    Fixture f([&clicked] {
        Scroll([&clicked] {
            for (int i = 0; i < 10; ++i) {
                Fill(Rectangle{}, {}) | Frame{.height = 30} | OnClick{[&clicked, i] { clicked = i; }};
            }
        });
    });
    scroll_to(f, 90);
    click(f.root(), {100, 10});
    EXPECT_EQ(clicked, 3);
}

TEST(Animation, ANewTextAndANewSizeAppearAtOnce) {
    State text{"before"};
    Fixture f([=] { Text(*text); });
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

} // namespace compose::appkit

// The motion between two looks of an element.
#include "fixture.hpp"

#include "../src/hover.hpp"
#include "../src/transition.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <cstddef>
#include <string>
#include <variant>
#include <vector>

namespace composi::ui {
namespace {

constexpr Color kRed{1, 0, 0};
constexpr Color kGreen{0, 1, 0};

/// The running animations with one key path.
std::vector<CABasicAnimation *> animations(CALayer *layer,
                                           NSString *key_path) {
    std::vector<CABasicAnimation *> found;
    for (NSString *key in layer.animationKeys) {
        auto *animation = static_cast<CABasicAnimation *>([layer animationForKey:key]);
        if ([animation.keyPath isEqualToString:key_path]) {
            found.push_back(animation);
        }
    }
    return found;
}

/// The distance at the start of the last animation with a key path, or 0 without one.
double distance(CALayer *layer,
                NSString *key_path) {
    auto const found = animations(layer, key_path);
    return found.empty() ? 0 : [found.back().fromValue doubleValue];
}

class AnimatedTest : public testing::Test {
protected:
    void SetUp() override {
        if (NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion) {
            GTEST_SKIP() << "Reduce motion is on";
        }
    }
};

} // namespace

TEST_F(AnimatedTest, MovesFromTheOldPlaceAndSize) {
    State on{false};
    Fixture f([=] {
        Fill(Rectangle{}, kRed)
           | Frame{*on ? 60.0 : 20.0, 20}
           | Padding{
               *on ? 100.0 : 0.0,
               0,
               0,
               0,
           }
           | Animated{*on, {.duration = 0.5}}
           | kWindow;
    });
    CALayer *layer = f.root().layer.sublayers[0];
    EXPECT_EQ(layer.animationKeys.count, 0u); // it appears at once
    on = true;
    f.app.update();
    EXPECT_EQ(layer.frame.origin.x, 100); // the layer is at its new place already
    EXPECT_EQ(distance(layer, @"bounds.size.width"), 20 - 60);
    EXPECT_EQ(distance(layer, @"position.x"), 10 - 130); // the centers
    ASSERT_EQ(animations(layer, @"position.x").size(), 1u);
    EXPECT_EQ(animations(layer, @"position.x")[0].duration, 0.5);
    EXPECT_EQ(animations(layer, @"position.y").size(), 0u);
}

TEST_F(AnimatedTest, OnlyItsValueStartsIt) {
    State on{false};
    State x{0.0};
    Fixture f([=] {
        Fill(Rectangle{}, kRed)
           | Frame{20, 20}
           | Padding{
               *x,
               0,
               0,
               0,
           }
           | Animated{*on}
           | kWindow;
    });
    CALayer *layer = f.root().layer.sublayers[0];
    x = 50;
    f.app.update();
    EXPECT_EQ(layer.animationKeys.count, 0u);
    on = true;
    f.app.update();
    EXPECT_EQ(layer.animationKeys.count, 0u); // nothing moved
    x = 60;
    f.app.update();
    EXPECT_EQ(layer.animationKeys.count, 0u); // the old change is used up
}

TEST_F(AnimatedTest, ASecondOneAddsToTheFirst) {
    State on{false};
    Fixture f([=] {
        Fill(Rectangle{}, kRed)
           | Frame{20, 20}
           | Padding{
               *on ? 50.0 : 0.0,
               0,
               0,
               0,
           }
           | Animated{*on}
           | kWindow;
    });
    CALayer *layer = f.root().layer.sublayers[0];
    on = true;
    f.app.update();
    on = false;
    f.app.update();
    auto const both = animations(layer, @"position.x");
    ASSERT_EQ(both.size(), 2u);
    EXPECT_TRUE(both[0].additive);
    EXPECT_EQ([both[0].fromValue doubleValue] + [both[1].fromValue doubleValue], 0); // it turns back from where it is
}

TEST_F(AnimatedTest, FadesAColorAndAnOpacity) {
    State on{false};
    Fixture f([=] {
        Fill(Capsule{}, *on ? kGreen : kRed)
           | Opacity{*on ? 0.25 : 1}
           | Animated{*on};
    });
    CALayer *outer = f.root().subviews[0].layer;
    on = true;
    f.app.update();
    EXPECT_EQ(f.root().subviews[0].alphaValue, 0.25);
    EXPECT_EQ(distance(outer, @"opacity"), 0.75);
    auto const color = animations(outer.sublayers[0], @"backgroundColor");
    ASSERT_EQ(color.size(), 1u);
    EXPECT_EQ(CGColorGetComponents((__bridge CGColorRef) color[0].fromValue)[0], 1);
}

TEST_F(AnimatedTest, ATextMovesButDoesNotStretch) {
    State on{false};
    Fixture f([=] {
        Text(*on ? "a long text" : "a")
           | Padding{
               *on ? 30.0 : 0.0,
               0,
               0,
               0,
           }
           | Animated{*on}
           | kWindow;
    });
    CALayer *layer = f.root().layer.sublayers[0];
    on = true;
    f.app.update();
    EXPECT_EQ(distance(layer, @"position.x"), -30);
    EXPECT_EQ(animations(layer, @"bounds.size.width").size(), 0u);
}

TEST_F(AnimatedTest, ANewTextInTheCenterStaysThere) {
    State text{""};
    Fixture f([=] {
        Text(*text)
           | Frame{100, 50}
           | Animated{*text}
           | kWindow;
    });
    CALayer *layer = f.root().layer.sublayers[0];
    text = "✓";
    f.app.update();
    EXPECT_EQ(layer.animationKeys.count, 0u); // the empty one was not visible
    text = "a longer text";
    f.app.update();
    EXPECT_NEAR(
       distance(layer, @"position.x"),
       0,
       0.5); // half a pixel, because a frame is on whole pixels
}

TEST_F(AnimatedTest, AViewMovesWithItsContentOnlyOnce) {
    State on{false};
    Fixture f([=] {
        Row([=] {
            Button("a", [] {});
            Fill(Rectangle{}, kRed) | Frame{10, 10};
        })
           | Padding{
               *on ? 30.0 : 0.0,
               0,
               0,
               0,
           }
           | Animated{*on}
           | kWindow;
    });
    NSView *view = button(f.root());
    on = true;
    f.app.update();
    EXPECT_EQ(distance(view.layer, @"position.x"), -30);
    EXPECT_EQ(view.subviews[0].layer.animationKeys.count, 0u);
}

TEST_F(AnimatedTest, TheLinesOfASectionMoveWithTheirRows) {
    State more{false};
    Fixture f([=] {
        Section([=] {
            Fill(Rectangle{}, kRed) | Frame{20, 10};
            if (*more) {
                Fill(Rectangle{}, kRed)
                   | Frame{20, 10}
                   | Transition{}; // another type, so the last row stays the same element
            }
            Fill(Rectangle{}, kRed) | Frame{20, 10};
        }) | Animated{*more}
           | kWindow;
    });
    CALayer *lines = nil;
    for (CALayer *layer in f.root().layer.sublayers) {
        lines = layer.sublayers.count > 0 ? layer : lines;
    }
    ASSERT_EQ(lines.sublayers.count, 1u);
    CALayer *line = lines.sublayers[0];
    more = true;
    f.app.update();
    EXPECT_EQ(lines.sublayers.count, 2u);
    EXPECT_EQ(line.superlayer, lines);
    EXPECT_EQ(distance(line, @"position.y"), -(10 + 2 * 8)); // the same as its row
}

TEST_F(AnimatedTest, AToggleMovesItsKnob) {
    State on{false};
    Fixture f([=] {
        Toggle(on) | kWindow;
    });
    CALayer *knob = button(f.root()).subviews[0].layer.sublayers[1];
    on = true;
    f.app.update();
    EXPECT_EQ(knob.frame.origin.x, 38 - 2 - 18);
    EXPECT_EQ(distance(knob, @"position.x"), 2 - 18);
}

namespace {

class TransitionTest : public AnimatedTest {
protected:
    /// Motion needs a visible window. This one is transparent and ignores the pointer.
    static void show(Fixture &f) {
        f.window().alphaValue = 0;
        f.window().ignoresMouseEvents = YES;
        [f.window() orderFrontRegardless];
        f.app.update();
    }

    static void wait(double seconds) {
        [NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
    }

    /// Waits for the end of a motion, for two seconds at most. A busy computer can run the end late.
    static bool wait_until(auto const &done) {
        for (int i = 0; i < 100 && !done(); ++i) {
            wait(0.02);
        }
        return done();
    }
};

/// The horizontal place at the start or at the end of the motion of a Transition.
double slide(NSValue *transform) {
    return transform.CATransform3DValue.m41;
}

constexpr Transition kShort{
    .scale = 0.5,
    .animation = {.duration = 0.05},
};

} // namespace

TEST_F(TransitionTest, AnElementComesAndGoesStepByStep) {
    State shown{false};
    Fixture f([=] {
        Column([=] {
            if (*shown) {
                Fill(Rectangle{}, kRed)
                   | Frame{20, 20}
                   | Transition{kShort};
            }
            Fill(Rectangle{}, kGreen) | Frame{20, 20};
        }) | kWindow;
    });
    show(f);
    shown = true;
    f.app.update();
    NSView *view = f.root().subviews.firstObject;
    ASSERT_NE(view, nil);
    EXPECT_EQ(animations(view.layer, @"opacity").size(), 1u);
    EXPECT_EQ(distance(view.layer, @"opacity"), 0);
    NSRect const frame = view.frame;

    shown = false;
    f.app.update();
    ASSERT_EQ(view.superview, f.root()); // it stays for its way out
    EXPECT_EQ(view.layer.sublayers.count, 1u);
    EXPECT_TRUE(NSEqualRects(view.frame, frame));
    f.app.update(); // another update leaves it there
    EXPECT_EQ(view.superview, f.root());
    wait(0.15);
    EXPECT_EQ(view.superview, nil);
}

TEST_F(TransitionTest, EachDirectionCanHaveItsOwnLookAndDelay) {
    State shown{false};
    Fixture f([=] {
        if (*shown) {
            Text("a") | AsymmetricTransition{
                .enter = {
                    .opacity = 0.5,
                    .animation = {
                        .duration = 0.05,
                        .delay = 10,
                    },
                },
                .exit = {
                    .opacity = 0.25,
                    .animation = {
                        .duration = 0.05,
                        .delay = 0.2,
                    },
                },
            };
        }
    });
    show(f);
    shown = true;
    f.app.update();
    NSView *view = f.root().subviews.firstObject;
    CABasicAnimation *enter = animations(view.layer, @"opacity").at(0);
    EXPECT_EQ([enter.fromValue doubleValue], 0.5);
    EXPECT_NEAR(
       enter.beginTime,
       [view.layer convertTime:CACurrentMediaTime()
                     fromLayer:nil]
          + 10,
       1);
    EXPECT_TRUE([enter.fillMode isEqualToString:kCAFillModeBackwards]);
    shown = false;
    f.app.update();
    EXPECT_EQ([animations(view.layer, @"opacity").at(0).toValue doubleValue], 0.25);
    wait(0.1);
    EXPECT_EQ(view.superview, f.root()); // the delay counts too
    wait(0.3);
    EXPECT_EQ(view.superview, nil);
}

TEST_F(TransitionTest, ADurationOfZeroTurnsOneDirectionOff) {
    State shown{false};
    Fixture f([=] {
        if (*shown) {
            Text("a") | AsymmetricTransition{
                .enter = {.animation = {.duration = 0}},
                .exit = {.animation = {.duration = 0}},
            };
        }
    });
    show(f);
    shown = true;
    f.app.update();
    EXPECT_EQ(f.root().subviews[0].layer.animationKeys.count, 0u);
    shown = false;
    f.app.update();
    EXPECT_EQ(f.root().subviews.count, 0u);
}

TEST_F(TransitionTest, ALeavingElementTakesNoClickAndNoFocus) {
    State shown{true};
    State text{"a"};
    int clicks = 0;
    int behind = 0;
    Fixture f([=, &clicks, &behind] {
        Box([=, &clicks, &behind] {
            Spacer()
               | Frame{200, 100}
               | OnClick{[&behind] {
                     ++behind;
                 }};
            if (*shown) {
                Column([=, &clicks] {
                    Button("a", [&clicks] {
                        ++clicks;
                    });
                    TextField(text);
                }) | Transition{kShort};
            }
        });
    });
    show(f);
    NSView *target = button(f.root(), 1);
    NSRect const place = [f.root() convertRect:target.bounds fromView:target];
    [f.window() makeFirstResponder:find<NSTextField>(f.root())];
    shown = false;
    f.app.update();
    ASSERT_NE(target.window, nil);
    EXPECT_EQ(f.window().firstResponder, f.window());
    click(f.root(), NSMakePoint(NSMidX(place), NSMidY(place)));
    EXPECT_EQ(clicks, 0);
    EXPECT_EQ(behind, 1);
    EXPECT_EQ(f.root().accessibilityChildren.count, 1u);
}

TEST_F(TransitionTest, OnlyTheOutermostElementMoves) {
    State shown{false};
    Fixture f([=] {
        Fill(Rectangle{}, kRed) | Transition{kShort}; // it comes with the window
        if (*shown) {
            Column([] {
                Fill(Rectangle{}, kRed) | Transition{kShort};
            });
        }
    });
    show(f);
    EXPECT_EQ(f.root().subviews[0].layer.animationKeys.count, 0u);
    shown = true;
    f.app.update();
    ASSERT_EQ(f.root().subviews.count, 2u);
    EXPECT_EQ(f.root().subviews[1].layer.animationKeys.count, 0u);
    shown = false;
    f.app.update();
    EXPECT_EQ(f.root().subviews.count, 1u);
}

TEST_F(TransitionTest, TwoElementsLeaveTogether) {
    State shown{true};
    Fixture f([=] {
        if (*shown) {
            Text("a") | Transition{kShort};
            Text("b") | Transition{kShort};
        }
    });
    show(f);
    shown = false;
    f.app.update();
    EXPECT_EQ(f.root().subviews.count, 2u);
    wait(0.15);
    EXPECT_EQ(f.root().subviews.count, 0u);
}

TEST_F(TransitionTest, ADialogFreesTheWindowAtOnceAndFadesOut) {
    State open{false};
    int clicks = 0;
    Fixture f([=, &clicks] {
        Button("a", [&clicks] {
            ++clicks;
        }) | Sheet{open, [] {
                       Text("b");
                   }};
    });
    show(f);
    open = true;
    f.app.update();
    NSView *overlay = f.root().subviews.lastObject;
    EXPECT_EQ(animations(overlay.layer, @"opacity").size(), 1u);
    EXPECT_EQ(animations(overlay.subviews[0].layer, @"transform").size(), 1u);
    open = false;
    f.app.update();
    EXPECT_EQ(f.root().subviews.lastObject, overlay);
    click(f.root(), button(f.root()));
    EXPECT_EQ(clicks, 1);
    open = true; // again, before the old one is gone
    f.app.update();
    EXPECT_EQ(f.root().subviews.count, 3u);
    wait(0.25);
    EXPECT_EQ(f.root().subviews.count, 2u);
    EXPECT_EQ(overlay.superview, nil);
}

TEST_F(TransitionTest, TheCalendarOfADatePickerOpensAndClosesAtOnce) {
    State date{std::chrono::sys_seconds{}};
    Fixture f([=] {
        DatePicker(date);
    });
    show(f);
    click(f.root(), button(f.root()));
    f.app.update();
    NSWindow *popup = f.front_window();
    ASSERT_NE(popup, f.window());
    EXPECT_EQ(popup.alphaValue, 1);
    EXPECT_EQ(f.front_root().subviews.firstObject.layer.animationKeys.count, 0u);
    OverlayElement::escape(f.window());
    f.app.update();
    EXPECT_FALSE(popup.visible);
}

TEST_F(TransitionTest, AHiddenElementHasAWayOutAndAWayBack) {
    State hidden{false};
    State hovered{false};
    State exists{true};
    Transition const side{
        .opacity = 1,
        .offset_fraction = {-1, 0},
        .animation = {.duration = 0.1},
    };
    Fixture f([=] {
        Box([=] {
            Scroll([=] {
                if (*exists) {
                    LazyColumn(
                       100,
                       [](std::size_t i) {
                           return i;
                       },
                       [](std::size_t) {
                           Fill(Rectangle{}, kRed) | Frame{.height = 30};
                       });
                }
            });
        }) | Hovered{hovered}
           | KeptAlive{
               .hidden = *hidden,
               .transition = AsymmetricTransition{side, side},
           };
    });
    show(f);
    NSView *view = f.root().subviews.firstObject;
    EXPECT_EQ(view.layer.animationKeys.count, 0u); // it did not come back from anything
    static_cast<ComposiPointerView *>(f.root()).pointer = NSMakePoint(100, 50);
    f.app.update();
    EXPECT_TRUE(hovered.peek());

    hidden = true;
    f.app.update();
    ASSERT_EQ(view.superview, f.root());
    EXPECT_EQ(slide(animations(view.layer, @"transform").at(0).toValue), -200);
    EXPECT_EQ(
       [f.root() hitTest:[f.root().superview convertPoint:NSMakePoint(100, 50) fromView:f.root()]],
       f.root());
    f.app.update();
    EXPECT_FALSE(hovered.peek());
    exists = false; // the scroll must not use the old stack
    f.app.update();
    EXPECT_TRUE(wait_until([&] {
        return view.superview == nil;
    }));
    EXPECT_EQ(view.layer.animationKeys.count, 0u);

    hidden = false;
    f.app.update();
    ASSERT_EQ(view.superview, f.root());
    EXPECT_EQ(slide(animations(view.layer, @"transform").at(0).fromValue), -200);
    hidden = true; // and back before the end
    f.app.update();
    hidden = false;
    f.app.update();
    wait(0.2);
    EXPECT_EQ(view.superview, f.root());
    EXPECT_FALSE(is_leaving(view));
}

TEST_F(TransitionTest, BothScreensOfANavigationStackMove) {
    using Route = std::variant<int>;
    NavigationPath<Route> const path{0};
    Fixture f([=] {
        NavigationStack(
           path,
           {[](int number) {
               Button(std::to_string(number), [] {});
           }});
    });
    show(f);
    auto const moving = [&] {
        return find_named(f.root(), "ComposiClipView").subviews;
    };
    ASSERT_EQ(moving().count, 1u);
    NSView *first = moving()[0];
    NSView *content = first.subviews[0]; // of the KeptAlive

    path.push(1);
    f.app.update();
    ASSERT_EQ(moving().count, 2u);
    NSView *second = moving()[1];
    EXPECT_EQ(slide(animations(second.layer, @"transform").at(0).fromValue), 200);
    EXPECT_EQ(content.superview, first);
    EXPECT_TRUE(NSEqualRects(
       [f.root() convertRect:content.bounds
                    fromView:content],
       f.root().bounds)); // it does not jump
    EXPECT_EQ(slide(animations(content.layer, @"transform").at(0).toValue), -200);
    EXPECT_TRUE(wait_until([&] {
        return content.superview == nil;
    }));

    path.pop();
    f.app.update();
    EXPECT_EQ(content.superview, first);
    EXPECT_EQ(slide(animations(content.layer, @"transform").at(0).fromValue), -200);
    EXPECT_EQ(slide(animations(second.layer, @"transform").at(0).toValue), 200);
    EXPECT_TRUE(wait_until([&] {
        return moving().count == 1;
    }));
}

TEST_F(TransitionTest, TheScreenInFrontDecidesHowANavigationStackMoves) {
    using Route = std::variant<int>;
    NavigationPath<Route> const path{0};
    Fixture f([=] {
        Box([=] {
            NavigationStack(
               path,
               {[](int number) {
                   Chain screen = Button(std::to_string(number), [] {});
                   if (number == 2) {
                       std::move(screen) | NavigationTransition::SlideUp;
                   }
               }});
        }) | NavigationStyle::Bar.with(NavigationTransition::None);
    });
    show(f);
    auto const moving = [&] {
        return find_named(f.root(), "ComposiClipView").subviews;
    };
    NSView *first = moving()[0];
    NSView *content = first.subviews[0];
    path.push(1); // with the transition of the style
    f.app.update();
    EXPECT_EQ(moving()[1].layer.animationKeys.count, 0u);
    EXPECT_EQ(content.superview, nil);

    path.push(2);
    f.app.update();
    NSView *top = moving()[2];
    NSValue *from = animations(top.layer, @"transform").at(0).fromValue;
    EXPECT_EQ(from.CATransform3DValue.m41, 0);
    EXPECT_EQ(from.CATransform3DValue.m42, 100);

    path.clear(); // the first screen comes back with the transition of the one that was in front
    f.app.update();
    NSValue *to = animations(top.layer, @"transform").at(0).toValue;
    EXPECT_EQ(to.CATransform3DValue.m42, 100);
    EXPECT_EQ(content.superview, first);
    CABasicAnimation *fade = animations(content.layer, @"opacity").at(0);
    EXPECT_EQ([fade.fromValue doubleValue], 0);
    EXPECT_EQ(fade.duration, 0.15);
    EXPECT_TRUE(wait_until([&] {
        return moving().count == 1;
    }));
}

TEST_F(TransitionTest, AReplacedScreenAndItsReplacementDoNotOverlap) {
    using Route = std::variant<int>;
    NavigationPath<Route> const path{0};
    path.push(1);
    Fixture f([=] {
        NavigationStack(
           path,
           {[](int number) {
               Button(std::to_string(number), [] {});
           }});
    });
    show(f);
    auto const moving = [&] {
        return find_named(f.root(), "ComposiClipView").subviews;
    };
    NSView *old = moving()[1];
    path.select(2);
    f.app.update();
    ASSERT_EQ(moving().count, 3u);
    EXPECT_EQ(slide(animations(old.layer, @"transform").at(0).toValue), 200);
    for (NSView *view in moving()) {
        if (view != old && view != moving()[0]) {
            EXPECT_EQ(slide(animations(view.layer, @"transform").at(0).fromValue), -200);
        }
    }
}

TEST_F(TransitionTest, ASplitViewMovesOnlyForItsPath) {
    using Route = std::variant<int>;
    NavigationPath<Route> const path{0};
    State width{70.0};
    Fixture f([=] {
        NavigationSplitView(
           path,
           width,
           {
               .min = 60,
               .min_rest = 80,
           },
           {[](int number) {
               Button(std::to_string(number), [] {});
           }});
    });
    [f.window() setContentSize:NSMakeSize(600, 100)];
    show(f);
    NSView *sidebar = find_named(f.root(), "ComposiClipView").subviews[0].subviews[0]; // of the KeptAlive
    path.select(1);
    f.app.update();
    NSView *side = find_named(
       f.root(),
       "ComposiClipView",
       1);
    ASSERT_EQ(side.subviews.count, 1u);
    EXPECT_EQ(side.subviews[0].layer.animationKeys.count, 0u); // a click in the sidebar only replaces the other side
    path.push(2);
    f.app.update();
    ASSERT_EQ(side.subviews.count, 2u);
    EXPECT_EQ(slide(animations(side.subviews[1].layer, @"transform").at(0).fromValue), 529);

    [f.window() setContentSize:NSMakeSize(300, 100)];
    f.app.update();
    EXPECT_EQ(sidebar.superview, nil); // a resize has no motion
    [f.window() setContentSize:NSMakeSize(600, 100)];
    f.app.update();
    EXPECT_NE(sidebar.superview, nil);
    EXPECT_EQ(sidebar.layer.animationKeys.count, 0u);
}

TEST_F(TransitionTest, TheOnlyContentOfAClipStaysVisibleOnItsWayOut) {
    State shown{true};
    Fixture f([=] {
        Box([=] {
            if (*shown) {
                Button("a", [] {}) | Transition{kShort};
            }
        }) | Clip{Rectangle{}};
    });
    show(f);
    NSView *leaving = find_named(f.root(), "ComposiClipView").subviews[0];
    shown = false;
    f.app.update();
    EXPECT_EQ(leaving.window, f.window());
    EXPECT_TRUE(wait_until([&] {
        return leaving.window == nil;
    }));
}

TEST_F(TransitionTest, TheWindowCanCloseDuringIt) {
    State shown{true};
    State open{true};
    Fixture f([=] {
        if (*shown) {
            Button("a", [] {})
               | Popover{open, [] {
                             Text("b");
                         }}
               | Transition{kShort};
        }
    });
    show(f);
    shown = false;
    f.app.update();
    EXPECT_EQ(f.root().subviews.count, 1u); // the popover of a removed element goes away at once
    [f.window() close];
    wait(0.1);
}

} // namespace composi::ui

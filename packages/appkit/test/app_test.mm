// The layers and the views of real widgets, in a window that is not on the screen.
#include "../src/text.hpp"
#include "fixture.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/composition.hpp"
#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace composi::ui {

TEST(Window, AnElementIsALayerUntilItHasAnEvent) {
    Fixture f([] {
        Column([] {
            Text("a")
               | Padding{4}
               | Background{[] {
                     Fill(Rectangle{}, {});
                 }};
            Text("b") | OnClick{[] {}};
        });
    });
    EXPECT_EQ(f.root().subviews.count, 1u);
    EXPECT_EQ(f.own_layers(f.root()), 2u); // the rectangle and the text "a"
    EXPECT_EQ(f.own_layers(f.root().subviews[0]), 1u);
}

TEST(Window, TheLayoutSetsTheFrames) {
    Fixture f([] {
        Row([] {
            Fill(Rectangle{}, {}) | Frame{.width = 30};
            Fill(Rectangle{}, {})
               | Padding{5}
               | OnClick{[] {}};
        });
    });
    EXPECT_TRUE(NSEqualRects(f.root().layer.sublayers[0].frame, NSMakeRect(0, 0, 30, 100)) || NSEqualRects(f.root().layer.sublayers[1].frame, NSMakeRect(0, 0, 30, 100)));
    NSView *view = f.root().subviews[0];
    EXPECT_TRUE(NSEqualRects(view.frame, NSMakeRect(30, 0, 170, 100)));
    EXPECT_TRUE(NSEqualRects(view.layer.sublayers[0].frame, NSMakeRect(5, 5, 160, 90))); // relative to the view

    [f.window() setContentSize:NSMakeSize(100, 50)];
    EXPECT_TRUE(NSEqualRects(view.frame, NSMakeRect(30, 0, 70, 50)));
}

TEST(Window, AClickChangesTheStateAndTheText) {
    State count{0};
    Fixture f([=] {
        Text("clicks " + std::to_string(*count))
           | Frame{
               .width = 200,
               .height = 100,
           }
           | OnClick{[=] {
                 count = *count + 1;
             }};
    });
    click(f.root(), {100, 50});
    EXPECT_EQ(*count, 1);
    f.app.update();
    EXPECT_STREQ(f.root().subviews[0].accessibilityLabel.UTF8String, "clicks 1");
}

TEST(Window, TheInnerClickWinsAndTheRestGoesToTheOuterOne) {
    std::string log;
    Fixture f([&log] {
        Row([&log] {
            Fill(Rectangle{}, {})
               | Frame{.width = 50}
               | OnClick{[&log] {
                     log += "inner ";
                 }};
            Fill(Rectangle{}, {});
        }) | OnClick{[&log] {
            log += "outer ";
        }};
    });
    click(f.root(), {10, 50});
    click(f.root(), {150, 50});
    EXPECT_EQ(log, "inner outer ");
}

TEST(Window, TheFrontViewGetsTheClickAfterItAppears) {
    std::string log;
    State show{false};
    Fixture f([&log, show] {
        Box([&log, show] {
            if (*show) {
                Fill(Rectangle{}, {}) | OnClick{[&log] {
                    log += "back ";
                }};
            }
            Fill(Rectangle{}, {}) | OnClick{[&log] {
                log += "front ";
            }};
        });
    });
    show = true;
    f.app.update();
    ASSERT_EQ(f.root().subviews.count, 2u);
    click(f.root(), {100, 50});
    EXPECT_EQ(log, "front ");
}

TEST(App, TheStateDecidesWhichWindowsAreOpen) {
    State open{true};
    State title{"a"};
    App app([=] {
        Window({.title = *title}, [] {
            Text("main");
        });
        if (*open) {
            Window(
               {.on_close = [=] {
                   open = false;
               }},
               [] {
                   Text("second");
               });
        }
    });
    ASSERT_EQ(app.windows().size(), 2u);
    NSWindow *first = app.windows()[0]->window();

    // The close button asks the app, and the window goes away with the next update.
    EXPECT_FALSE([app.windows()[1]->window().delegate windowShouldClose:app.windows()[1]->window()]);
    EXPECT_EQ(app.windows().size(), 2u);
    title = "b";
    app.update();
    ASSERT_EQ(app.windows().size(), 1u);
    EXPECT_EQ(app.windows()[0]->window(), first);
    EXPECT_STREQ(first.title.UTF8String, "b");

    // Without on_close, the native window closes immediately.
    EXPECT_TRUE([first.delegate windowShouldClose:first]);
    EXPECT_FALSE(app.windows()[0]->is_open());
}

TEST(App, AHiddenTitleBarGivesItsSpaceToTheContent) {
    State bar{false};
    int clicks = 0;
    App app([=, &clicks] {
        Window(
           {
               .title = "a",
               .width = 200,
               .height = 100,
               .title_bar = *bar,
           },
           [&clicks] {
               Fill(Rectangle{}, {}) | OnClick{[&clicks] {
                   ++clicks;
               }};
           });
    });
    app.update();
    NSWindow *window = app.windows().at(0)->window();
    EXPECT_TRUE(NSEqualSizes(window.contentView.frame.size, NSMakeSize(200, 100)));
    EXPECT_EQ(window.frame.size.height, 100);
    EXPECT_EQ(window.titleVisibility, NSWindowTitleHidden);
    EXPECT_FALSE([window standardWindowButton:NSWindowCloseButton].hidden);

    // The bar is transparent for a click too. The hit test starts at the frame of the window.
    NSView *hit = [window.contentView.superview hitTest:NSMakePoint(150, 95)];
    EXPECT_EQ(hit, window.contentView.subviews[0]);
    EXPECT_FALSE(hit.mouseDownCanMoveWindow);

    bar = true;
    app.update();
    EXPECT_TRUE(NSEqualSizes(window.contentView.frame.size, NSMakeSize(200, 100)));
    EXPECT_GT(window.frame.size.height, 100);
    EXPECT_EQ(window.titleVisibility, NSWindowTitleVisible);
}

TEST(App, TheLimitsApplyToTheSizeOfTheWindow) {
    State<double> width{200};
    State<std::optional<double>> min{std::nullopt};
    State<std::optional<double>> max{std::nullopt};
    App app([=] {
        Window(
           {
               .width = *width,
               .height = 100,
               .min_width = *min,
               .max_width = *max,
           },
           [] {});
    });
    app.update();
    NSWindow *window = app.windows().at(0)->window();
    auto const size = [&] {
        return window.contentView.frame.size;
    };
    EXPECT_EQ(size().width, 200);

    min = 300;
    app.update();
    EXPECT_TRUE(NSEqualSizes(size(), NSMakeSize(300, 100)));
    EXPECT_TRUE(NSEqualSizes(window.contentMinSize, NSMakeSize(300, 0)));

    max = 400;
    width = 900;
    app.update();
    EXPECT_EQ(size().width, 400);
    EXPECT_EQ(window.contentMaxSize.width, 400);
    EXPECT_GT(window.contentMaxSize.height, 100000);

    // Without a limit, the window keeps its size.
    min = std::nullopt;
    max = std::nullopt;
    app.update();
    EXPECT_EQ(size().width, 400);
    EXPECT_EQ(window.contentMinSize.width, 0);
}

TEST(App, AFontOnAWindowAppliesToItsContent) {
    App app([] {
        Window({}, [] {
            Text("x");
        }) | Font{.size = 60};
    });
    app.update();
    EXPECT_GT(app.windows().at(0)->window().contentView.layer.sublayers[0].frame.size.height, 60);
}

TEST(App, AMisplacedWindowGivesAnError) {
    EXPECT_THROW(App([] {
                     Text("no window");
                 }),
                 std::logic_error);
    EXPECT_THROW(App([] {
                     Window({}, [] {
                         Window({}, [] {});
                     });
                 }),
                 std::logic_error);
}

TEST(Style, TheNearestFontWinsForEachMember) {
    Fixture f([] {
        Column([] {
            Text("x") | Font{.size = 40};
            Text("x");
        }) | Font{
            .size = 10,
            .weight = Weight::Bold,
        };
    });
    std::vector<double> heights;
    for (CALayer *layer in f.root().layer.sublayers) {
        heights.push_back(layer.frame.size.height);
    }
    ASSERT_EQ(heights.size(), 2u);
    EXPECT_GT(heights[0], 40);
    EXPECT_LT(heights[1], 20);
}

TEST(Text, WrapsAtTheOfferedWidth) {
    TextElement text;
    text.set(
       "one two three four",
       {},
       kUnlimited);
    Size const ideal = text.measure({});
    Size const narrow = text.measure({ideal.width / 2, std::nullopt});
    EXPECT_LE(narrow.width, ideal.width / 2);
    EXPECT_GE(narrow.height, ideal.height * 2 - 1);
}

TEST(Text, ANewTextOrFontGetsANewSize) {
    TextElement text;
    auto const height = [&](std::string const &value, TextStyle const &style) {
        text.set(
           value,
           style,
           kUnlimited);
        text.reset();
        return text.measure({60, std::nullopt}).height;
    };
    double const one_line = height("one", {});
    EXPECT_GT(height("one two three four", {}), one_line * 2 - 1);
    EXPECT_EQ(height("one", {}), one_line);
    EXPECT_GT(height("one", {.size = 40}), one_line * 2);
}

// AppKit keeps its own order of the subviews, so zPosition gives the paint order. A bitmap from renderInContext ignores it.
TEST(Window, LayersAndViewsShareOnePaintOrder) {
    Fixture f([] {
        Fill(RoundedRectangle{2}, {})
           | OnClick{[] {}}
           | Background{[] {
                 Fill(RoundedRectangle{1}, {});
             }}
           | Overlay{[] {
                 Fill(RoundedRectangle{3}, {});
             }};
    });
    NSArray<CALayer *> *layers = [f.root().layer.sublayers sortedArrayUsingDescriptors:@[ [NSSortDescriptor sortDescriptorWithKey:@"zPosition" ascending:YES] ]];
    ASSERT_EQ(layers.count, 3u);
    EXPECT_EQ(layers[0].cornerRadius, 1);
    EXPECT_EQ(layers[1], f.root().subviews[0].layer);
    EXPECT_EQ(layers[2].cornerRadius, 3);
}

TEST(Pixels, ATextIsUprightAndAtTheTop) {
    // An "L" has its long line at the bottom.
    Fixture f([] {
        Text("L")
           | Font{
               .size = 60,
               .weight = Weight::Bold,
           }
           | Foreground{{0, 0, 0}}
           | kWindow;
    });
    Bitmap const bitmap(f.root());
    int first = 0;
    while (first < Bitmap::kHeight && bitmap.dark(first, first + 1) == 0) {
        ++first;
    }
    int last = Bitmap::kHeight - 1;
    while (last > first && bitmap.dark(last, last + 1) == 0) {
        --last;
    }
    ASSERT_GT(last - first, 30);
    EXPECT_LT(last, 75);
    EXPECT_GT(bitmap.dark(last - 5, last), 2 * bitmap.dark(first, first + 5));
}

TEST(WindowMetrics, HasTheSizeTiersOfTheWindow) {
    std::vector<WindowMetrics> runs;
    Fixture f([&runs] {
        runs.push_back(window_metrics.current());
    }); // 200 x 100
    ASSERT_EQ(runs.size(), 1u);
    EXPECT_EQ(runs[0].width_tier, SizeTier::Compact);
    EXPECT_EQ(runs[0].height_tier, SizeTier::Compact);

    auto const resize = [&](double width, double height) {
        [f.window() setContentSize:NSMakeSize(width, height)];
        f.app.update();
    };
    resize(599, 479);
    EXPECT_EQ(runs.size(), 1u); // the same tiers
    resize(600, 480);
    ASSERT_EQ(runs.size(), 2u);
    EXPECT_EQ(runs[1].width_tier, SizeTier::Medium);
    EXPECT_EQ(runs[1].height_tier, SizeTier::Medium);
    resize(840, 480);
    ASSERT_EQ(runs.size(), 3u);
    EXPECT_EQ(runs[2].width_tier, SizeTier::Expanded);
    EXPECT_EQ(runs[2].height_tier, SizeTier::Medium);
}

TEST(App, TheContentFollowsTheAppearanceOfTheSystem) {
    NSApplication *app = [NSApplication sharedApplication];
    NSAppearance *before = app.appearance;
    app.appearance = [NSAppearance appearanceNamed:NSAppearanceNameAqua];
    std::vector<Appearance> seen;
    Fixture f([&] {
        seen.push_back(system_appearance.current());
    });
    seen = {seen.back()};
    app.appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    f.app.update();
    app.appearance = before;
    EXPECT_EQ(seen, (std::vector{Appearance::Light, Appearance::Dark}));
}

} // namespace composi::ui

// The scroll position, the clicks inside a scroll, and the lazy stacks.
#include "fixture.hpp"

#include "click.hpp"
#include "scroll.hpp"
#include "text.hpp"

#include "composi/reactive/state.hpp"

#include <stdexcept>
#include <string>

namespace composi::ui {
namespace {

ScrollElement &scroll(Fixture &f) {
    return *f.all<ScrollElement>().at(0);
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

} // namespace

TEST(Scroll, AWheelMovesTheContentWithinItsLimits) {
    State<int> count{10};
    Fixture f(lines({}, count));
    EXPECT_EQ(scroll(f).offset(), 0);
    f.window().wheel_turned(
       {50, 50},
       {0, 70},
       true);
    EXPECT_NEAR(
       scroll(f).offset(),
       70,
       1);
    f.window().wheel_turned(
       {50, 50},
       {0, 10000},
       true);
    EXPECT_NEAR(
       scroll(f).offset(),
       200,
       1);
    f.window().wheel_turned(
       {50, 50},
       {0, -10000},
       true);
    EXPECT_NEAR(
       scroll(f).offset(),
       0,
       1);
}

TEST(Scroll, StaysAtTheEndOnlyWhileTheUserIsThere) {
    State<int> count{10};
    Fixture f(lines({.start = Align::End}, count));
    EXPECT_NEAR(
       scroll(f).offset(),
       200,
       1);
    count = 12;
    f.app.update();
    EXPECT_NEAR(
       scroll(f).offset(),
       260,
       1);
    f.window().wheel_turned(
       {50, 50},
       {0, -100},
       false);
    count = 14;
    f.app.update();
    EXPECT_NEAR(
       scroll(f).offset(),
       160,
       1);
}

TEST(Scroll, AWheelGoesToTheScrollOfItsDirection) {
    Fixture f([] {
        Scroll([] {
            Scroll({.axis = Axis::Horizontal}, [] {
                Fill(Rectangle{}, {}) | Frame{500, 50};
            });
            Spacer() | Frame{.height = 300};
        });
    });
    auto const scrolls = f.all<ScrollElement>();
    f.window().wheel_turned(
       {50, 20},
       {40, 0},
       false);
    f.window().wheel_turned(
       {50, 20},
       {0, 30},
       false);
    EXPECT_NEAR(
       scrolls[0]->offset(),
       30,
       1);
    EXPECT_NEAR(
       scrolls[1]->offset(),
       40,
       1);
}

TEST(Scroll, AClickGoesToTheVisibleElement) {
    int clicked = -1;
    Fixture f([&] {
        Scroll([&] {
            for (int i = 0; i < 10; ++i) {
                Fill(Rectangle{}, {})
                   | Frame{.height = 30}
                   | OnClick{[&clicked, i] {
                         clicked = i;
                     }};
            }
        });
    });
    f.window().wheel_turned(
       {50, 50},
       {0, 90},
       false);
    f.click({50, 10});
    EXPECT_EQ(clicked, 3);
}

TEST(Scroll, TabMakesTheButtonVisible) {
    Fixture f([] {
        Scroll([] {
            Button("a", [] {});
            Spacer() | Frame{.height = 400};
            Button("b", [] {});
        });
    });
    f.key({.key = kTabKey});
    f.key({.key = kTabKey});
    EXPECT_GT(scroll(f).offset(), 300);
}

TEST(SafeAreaInset, TheBarBlocksTheListBehindIt) {
    std::string log;
    Fixture f([&] {
        Scroll([&] {
            for (int i = 0; i < 10; ++i) {
                Fill(Rectangle{}, {})
                   | Frame{.height = 30}
                   | OnClick{[&] {
                         log += "row ";
                     }};
            }
        }) | SafeAreaInset{Edge::Bottom, [&] {
                               Fill(Rectangle{}, {}) | Frame{.height = 40};
                           }};
    });
    f.click({50, 90});
    EXPECT_EQ(log, "");
    f.click({50, 30});
    EXPECT_EQ(log, "row ");
    f.window().wheel_turned(
       {50, 30},
       {0, 10000},
       false);
    EXPECT_NEAR(
       scroll(f).offset(),
       240,
       1); // the last row can leave the bar
}

TEST(SafeAreaInset, NeedsAVerticalScroll) {
    EXPECT_THROW(Fixture([] {
                     Text("a") | SafeAreaInset{Edge::Top, 10};
                 }),
                 std::logic_error);
}

TEST(LazyColumn, CreatesOnlyTheRowsNearTheVisiblePart) {
    Fixture f([] {
        Scroll([] {
            LazyColumn(
               10000,
               [](std::size_t i) {
                   return i;
               },
               [](std::size_t i) {
                   Text(std::to_string(i)) | Frame{.height = 30};
               });
        });
    });
    EXPECT_LT(f.all<TextElement>().size(), 60U);
    f.window().wheel_turned(
       {50, 50},
       {0, 90000},
       false);
    f.app.update();
    auto const texts = f.all<TextElement>();
    EXPECT_LT(texts.size(), 60U);
    EXPECT_GT(std::stoi(texts.back()->description()), 2500);
}

} // namespace composi::ui

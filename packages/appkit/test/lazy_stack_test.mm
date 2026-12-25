// The items that a LazyColumn and a LazyRow create, and the scroll position while the heights and the rows change.
#include "fixture.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/reactive/effect.hpp"
#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <map>
#include <numeric>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace composi::ui {
namespace {

using Ids = std::vector<std::size_t>;

NSScrollView *scroll_view(Fixture &f) {
    return static_cast<NSScrollView *>(f.root().subviews[0]);
}
double offset(Fixture &f) {
    return scroll_view(f).contentView.bounds.origin.y;
}
double height(Fixture &f) {
    return scroll_view(f).documentView.frame.size.height;
}
NSArray<CALayer *> *rows(Fixture &f) {
    return scroll_view(f).documentView.layer.sublayers;
}

void scroll_to(Fixture &f,
               double y) {
    [scroll_view(f).contentView scrollToPoint:NSMakePoint(0, y)];
    f.app.update(); // the main queue does this in an app
}

Ids numbers(std::size_t count,
            std::size_t first = 0) {
    Ids ids(count);
    std::iota(
       ids.begin(),
       ids.end(),
       first);
    return ids;
}

/// One rectangle for each id, in a window of 200 x 100.
NodeBuilder list(ScrollOptions options,
                 State<Ids> ids,
                 std::function<double(std::size_t)> height_of) {
    return [=] {
        Scroll(options, [=] {
            Ids const all = *ids;
            LazyColumn(
               all.size(),
               [=](std::size_t i) {
                   return all[i];
               },
               [=](std::size_t i) {
                   Fill(Rectangle{}, {}) | Frame{.height = height_of(all[i])};
               });
        });
    };
}

double same(std::size_t) {
    return 30;
}
double mixed(std::size_t id) {
    return 20 + static_cast<double>(id * 7 % 5) * 20;
} // 20 to 100

/// A list with a text field in each row. Each row counts how often it starts and stops.
struct Inputs {
    State<Ids> ids{numbers(1'000)};
    State<std::string> text{""};
    std::map<std::size_t, int> alive;

    NodeBuilder content() {
        return [ids = ids, text = text, alive = &alive] {
            Scroll([=] {
                Ids const all = *ids;
                LazyColumn(
                   all.size(),
                   [=](std::size_t i) {
                       return all[i];
                   },
                   [=](std::size_t i) {
                       std::size_t const id = all[i];
                       Effect([=] {
                           ++(*alive)[id];
                           return [=] {
                               --(*alive)[id];
                           };
                       });
                       TextField(text)
                          | Frame{.height = 30}
                          | Background{[] {
                                Fill(Rectangle{}, {});
                            }}; // the field is 16 high, in the middle
                   });
            });
        };
    }
};

/// Gives the focus to the text field at `y` in the document, as a click does.
NSTextField *focus_at(Fixture &f,
                      double y) {
    for (NSView *view in scroll_view(f).documentView.subviews) {
        if (NSMinY(view.frame) <= y && NSMaxY(view.frame) > y) {
            [f.window() makeFirstResponder:view];
            f.app.update();
            return static_cast<NSTextField *>(view);
        }
    }
    return nil;
}

/// The place on the screen of the row with a height that no other row has.
double place_of(Fixture &f,
                double row_height) {
    for (CALayer *layer in rows(f)) {
        if (layer.frame.size.height == row_height) {
            return layer.frame.origin.y - offset(f);
        }
    }
    return NAN;
}

/// True if the rows cover the whole visible part, without a gap.
bool covers(Fixture &f) {
    std::set<std::pair<double, double>> frames;
    for (CALayer *layer in rows(f)) {
        frames.insert({layer.frame.origin.y, CGRectGetMaxY(layer.frame)});
    }
    double y = offset(f);
    for (auto const &[top, bottom] : frames) {
        if (top <= y && bottom > y) {
            y = bottom;
        }
    }
    return y >= offset(f) + 100;
}

} // namespace

TEST(LazyColumn, CreatesOnlyTheRowsNearTheVisiblePart) {
    State ids{numbers(10'000)};
    Fixture f(list(
       {},
       ids,
       same));
    EXPECT_EQ(height(f), 300'000);
    EXPECT_LE(rows(f).count, 20u);
    EXPECT_TRUE(covers(f));
    for (double const y : {40.0, 150'000.0, 299'900.0, 0.0}) {
        scroll_to(f, y);
        EXPECT_EQ(offset(f), y);
        EXPECT_LE(rows(f).count, 20u);
        EXPECT_TRUE(covers(f)) << y;
    }
}

TEST(LazyColumn, StartsAtTheEndAndFollowsIt) {
    State ids{numbers(10'000)};
    Fixture f(list(
       {.start = Align::End},
       ids,
       mixed));
    EXPECT_EQ(offset(f), height(f) - 100);
    EXPECT_TRUE(covers(f));
    ids = numbers(10'001);
    f.app.update();
    EXPECT_EQ(offset(f), height(f) - 100);
    EXPECT_TRUE(covers(f));
    EXPECT_LE(rows(f).count, 40u);
}

TEST(LazyColumn, AScrollMovesTheRowsByTheSameDistance) {
    State ids{numbers(10'000)};
    // Row 9'970 has its own height, so the test can find it.
    Fixture f(list(
       {.start = Align::End},
       ids,
       [](std::size_t id) {
           return id == 9'970 ? 33 : mixed(id);
       }));
    double previous = NAN;
    int seen = 0;
    for (int i = 0; i < 300; ++i) {
        scroll_to(f, offset(f) - 10);
        ASSERT_TRUE(covers(f)) << i;
        double const place = place_of(f, 33);
        if (!std::isnan(place) && !std::isnan(previous)) {
            ASSERT_NEAR(place, previous + 10, 1) << i; // a row above got its true height, and nothing jumped
            ++seen;
        }
        previous = place;
    }
    EXPECT_GT(seen, 20);
}

TEST(LazyColumn, NewRowsAboveKeepThePlaceAndTheState) {
    State ids{numbers(1'000, 5'000)};
    int created = 0;
    Fixture f([=, &created] {
        Scroll([=, &created] {
            Ids const all = *ids;
            LazyColumn(
               all.size(),
               [=](std::size_t i) {
                   return all[i];
               },
               [=, &created](std::size_t i) {
                   Effect([&created] {
                       ++created;
                   });
                   Fill(Rectangle{}, {}) | Frame{.height = all[i] == 5'500 ? 33.0 : 30.0};
               });
        });
    });
    scroll_to(f, 500 * 30 - 20);
    double const place = place_of(f, 33);
    ASSERT_FALSE(std::isnan(place));
    created = 0;
    ids = numbers(1'500, 4'500);
    f.app.update();
    EXPECT_NEAR(
       place_of(f, 33),
       place,
       1);
    EXPECT_EQ(created, 0);
}

TEST(LazyColumn, FewerRowsLeaveNoGap) {
    State ids{numbers(1'000)};
    Fixture f(list(
       {},
       ids,
       same));
    scroll_to(f, 20'000);
    ids = numbers(10);
    f.app.update();
    EXPECT_EQ(height(f), 300);
    EXPECT_EQ(offset(f), 200);
    EXPECT_TRUE(covers(f));
    ids = Ids{};
    f.app.update();
    EXPECT_EQ(rows(f).count, 0u);
    ids = numbers(1'000);
    f.app.update();
    EXPECT_TRUE(covers(f));
}

TEST(LazyColumn, ANewWidthKeepsTheFirstVisibleRow) {
    State ids{numbers(10'000)};
    Fixture f([=] {
        Scroll([=] {
            Ids const all = *ids;
            LazyColumn(
               all.size(),
               [=](std::size_t i) {
                   return all[i];
               },
               [=](std::size_t i) {
                   if (all[i] == 5'000) {
                       Fill(Rectangle{}, {}) | Frame{.height = 33};
                   } else {
                       Text("A text that needs more lines in a narrow window than in a wide one");
                   }
               });
        });
    });
    for (int i = 0; i < 4; ++i) { // the estimates change until the rows have their heights
        double const place = place_of(f, 33);
        scroll_to(f, std::isnan(place) ? height(f) / 2 : offset(f) + place);
    }
    ASSERT_NEAR(
       place_of(f, 33),
       0,
       1);
    [f.window() setContentSize:NSMakeSize(120, 100)];
    EXPECT_NEAR(
       place_of(f, 33),
       0,
       1);
}

TEST(LazyColumn, OtherContentAndTheSpacingKeepTheirPlace) {
    Fixture f([] {
        Scroll([] {
            Fill(Rectangle{}, {}) | Frame{.height = 40};
            LazyColumn(
               3,
               [](std::size_t i) {
                   return i;
               },
               [](std::size_t) {
                   Fill(Rectangle{}, {}) | Frame{.height = 30};
               },
               {.spacing = 5});
            Fill(Rectangle{}, {}) | Frame{.height = 50};
        });
    });
    std::vector<double> tops;
    for (CALayer *layer in rows(f)) {
        tops.push_back(layer.frame.origin.y);
    }
    std::ranges::sort(tops);
    EXPECT_EQ(tops, (std::vector<double>{0, 40, 75, 110, 140}));
}

TEST(LazyColumn, TheRowWithTheFocusStaysOutOfView) {
    Inputs inputs;
    Fixture f(inputs.content());
    [f.window() makeFirstResponder:nil];
    f.app.update();
    NSTextField *field = focus_at(f, 45); // row 1
    ASSERT_NE(field.currentEditor, nil);
    NSText *editor = field.currentEditor;
    [editor insertText:@"ab"];
    editor.selectedRange = NSMakeRange(1, 0);

    for (double const y : {500.0, 20'000.0, 29'900.0}) {
        scroll_to(f, y);
        EXPECT_TRUE(covers(f));
        EXPECT_EQ(inputs.alive[1], 1);
        EXPECT_EQ(inputs.alive[0], 0); // only this row stays
        EXPECT_EQ(field.currentEditor, editor);
        EXPECT_EQ(offset(f), y);
    }
    [editor insertText:@"c"]; // the cursor is still between the two letters
    EXPECT_EQ(*inputs.text, "acb");
    EXPECT_EQ(field.frame.origin.y, 30 + 7);

    [f.window() makeFirstResponder:nil];
    f.app.update();
    EXPECT_EQ(inputs.alive[1], 0);
}

TEST(LazyColumn, AChangeOfTheRowsKeepsTheFocus) {
    Inputs inputs;
    Fixture f(inputs.content());
    [f.window() makeFirstResponder:nil];
    f.app.update();
    NSTextField *field = focus_at(f, 45);
    NSText *editor = field.currentEditor;
    ASSERT_NE(editor, nil);

    Ids moved = numbers(1'000);
    std::erase(moved, 1);
    moved.push_back(1); // from the start of the list to its end, in one update
    inputs.ids = moved;
    f.app.update();
    EXPECT_EQ(inputs.alive[1], 1);
    EXPECT_EQ(field.currentEditor, editor);
    EXPECT_EQ(field.frame.origin.y, 999 * 30 + 7);

    std::erase(moved, 1); // a row that is gone does not stay
    inputs.ids = moved;
    f.app.update();
    EXPECT_EQ(inputs.alive[1], 0);
    EXPECT_TRUE(covers(f));
}

TEST(LazyRow, CreatesOnlyTheItemsNearTheVisiblePart) {
    Fixture f([] {
        Scroll({.axis = Axis::Horizontal}, [] {
            LazyRow(
               10'000,
               [](std::size_t i) {
                   return i;
               },
               [](std::size_t i) {
                   Fill(Rectangle{}, {}) | Frame{mixed(i), 40};
               },
               {.spacing = 5});
        });
    });
    NSScrollView *scroll = scroll_view(f);
    EXPECT_EQ(scroll.frame.size.height, 40); // as high as its content, in the middle of the window
    EXPECT_EQ(scroll.frame.origin.y, 30);
    EXPECT_EQ(scroll.documentView.frame.size.height, 40);
    EXPECT_GT(scroll.documentView.frame.size.width, 500'000);
    for (double const x : {0.0, 300'000.0, 250.0}) {
        [scroll.contentView scrollToPoint:NSMakePoint(x, 0)];
        f.app.update();
        EXPECT_LE(rows(f).count, 45u);
        double left = INFINITY;
        double right = 0;
        for (CALayer *layer in rows(f)) {
            left = std::min(left, CGRectGetMinX(layer.frame));
            right = std::max(right, CGRectGetMaxX(layer.frame));
        }
        NSRect const visible = scroll.contentView.bounds;
        EXPECT_LE(left, NSMinX(visible) + 5) << x;
        EXPECT_GE(right, NSMaxX(visible)) << x;
    }
}

TEST(LazyRow, AScrollBackMovesTheItemsByTheSameDistance) {
    Fixture f([] {
        Scroll(
           {
               .axis = Axis::Horizontal,
               .start = Align::End,
           },
           [] {
               LazyRow(
                  1'000,
                  [](std::size_t i) {
                      return i;
                  },
                  [](std::size_t i) {
                      Fill(Rectangle{}, {}) | Frame{i == 950 ? 33 : mixed(i), 40};
                  });
           });
    });
    NSScrollView *scroll = scroll_view(f);
    EXPECT_EQ(NSMaxX(scroll.contentView.bounds), scroll.documentView.frame.size.width); // it starts at the right end
    double previous = NAN;
    int seen = 0;
    for (int i = 0; i < 400; ++i) {
        [scroll.contentView scrollToPoint:NSMakePoint(scroll.contentView.bounds.origin.x - 10, 0)];
        f.app.update();
        double place = NAN;
        for (CALayer *layer in rows(f)) {
            if (layer.frame.size.width == 33) {
                place = layer.frame.origin.x - scroll.contentView.bounds.origin.x;
            }
        }
        if (!std::isnan(place) && !std::isnan(previous)) {
            ASSERT_NEAR(place, previous + 10, 1) << i;
            ++seen;
        }
        previous = place;
    }
    EXPECT_GT(seen, 20);
}

TEST(LazyRow, AColumnOffersZeroFirstAndTheEstimateIsStillGood) {
    // An image that keeps its proportions has no width at a height of zero.
    Fixture f([] {
        Column([] {
            Text("title");
            Scroll({.axis = Axis::Horizontal}, [] {
                LazyRow(
                   1'000,
                   [](std::size_t i) {
                       return i;
                   },
                   [](std::size_t) {
                       Fill(Circle{}, {}) | Frame{.max_height = 40};
                   });
            });
        });
    });
    NSScrollView *scroll = scroll_view(f);
    EXPECT_EQ(scroll.documentView.frame.size.width, 40'000);
    EXPECT_LE(rows(f).count, 20u);
}

TEST(LazyRow, ColumnsOfTheirOwnInARow) {
    Fixture f([] {
        Scroll({.axis = Axis::Horizontal}, [] {
            LazyRow(
               100,
               [](std::size_t i) {
                   return i;
               },
               [](std::size_t) {
                   Scroll([] {
                       LazyColumn(
                          1'000,
                          [](std::size_t i) {
                              return i;
                          },
                          [](std::size_t) {
                              Fill(Rectangle{}, {}) | Frame{.height = 30};
                          });
                   }) | Frame{.width = 80};
               });
        });
    });
    NSView *document = scroll_view(f).documentView;
    EXPECT_EQ(document.frame.size.width, 8'000);
    EXPECT_LE(document.subviews.count, 10u);
    for (NSScrollView *inner in document.subviews) {
        EXPECT_EQ(inner.frame.size.height, 100);
        EXPECT_EQ(inner.documentView.frame.size.height, 30'000);
        EXPECT_GE(inner.documentView.layer.sublayers.count, 4u);
        EXPECT_LE(inner.documentView.layer.sublayers.count, 20u);
    }
}

TEST(LazyColumn, NeedsAScrollInItsDirection) {
    auto const key = [](std::size_t i) {
        return i;
    };
    auto const item = [](std::size_t) {
        Fill(Rectangle{}, {}) | Frame{30, 30};
    };
    EXPECT_THROW(Fixture([=] {
                     LazyColumn(
                        10,
                        key,
                        item);
                 }),
                 std::logic_error);
    EXPECT_THROW(Fixture([=] {
                     Scroll([=] {
                         LazyRow(
                            10,
                            key,
                            item);
                     });
                 }),
                 std::logic_error);
    EXPECT_THROW(Fixture([=] {
                     Scroll({.axis = Axis::Horizontal}, [=] {
                         LazyColumn(
                            10,
                            key,
                            item);
                     });
                 }),
                 std::logic_error);
    EXPECT_NO_THROW(Fixture([=] {
        Scroll([=] {
            Column([=] {
                LazyColumn(
                   10,
                   key,
                   item);
            }) | Padding{8};
        });
    }));
}

TEST(LazyColumn, AScrollInAnAppCreatesTheRowsWithoutAnUpdateCall) {
    State ids{numbers(10'000)};
    Fixture f(list(
       {},
       ids,
       same));
    [scroll_view(f).contentView scrollToPoint:NSMakePoint(0, 90'000)];
    EXPECT_FALSE(covers(f));
    CFRunLoopRunInMode(
       kCFRunLoopDefaultMode,
       0.05,
       false);
    EXPECT_TRUE(covers(f));
}

} // namespace composi::ui

// Table: the columns, the order, and the widths. The selection is the one of List.
#include "fixture.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <vector>

namespace composi::ui {
namespace {

using One = std::optional<int>;

/// No space at the sides, and rows of 20. The header is also 20 high.
TableStyle const plain{[](TableStyleConfiguration const &configuration) {
    configuration.cells() | Frame{.height = 20};
}};

/// The first letter of each row, from the names for VoiceOver.
std::string order(Fixture &f) {
    std::string all;
    for (id element in [f.root() accessibilityChildren]) {
        if ([[element accessibilityRole] isEqual:NSAccessibilityScrollAreaRole]) {
            for (id row in [element accessibilityChildren]) {
                all += [[row accessibilityLabel] UTF8String];
                all += ' ';
            }
        }
    }
    return all;
}

struct Item {
    char const *name;
    int size;
};
constexpr Item kItems[] = {
    {"b", 2},
    {"c", 1},
    {"a", 2},
};

std::vector<TableColumn<int>> columns() {
    return {
        {
            .title = "Name",
            .cell = [](int id) {
                Text(kItems[id].name);
            },
            .less = [](int a, int b) {
                return std::string(kItems[a].name) < kItems[b].name;
            },
        },
        {
            .title = "Size",
            .cell = [](int id) {
                Text(std::to_string(kItems[id].size));
            },
            .width = 60,
            .less = [](int a, int b) {
                return kItems[a].size < kItems[b].size;
            },
        },
    };
}

} // namespace

TEST(Table, AClickOnATitleSortsTheRows) {
    State<One> selected{One{0}};
    State sort{TableSort{}};
    Fixture f([=] {
        Table(
           std::vector{0, 1, 2},
           selected,
           columns(),
           {.sort = sort})
           | plain;
    });
    EXPECT_EQ(order(f), "b 2 c 1 a 2 ");
    click(f.root(), button(f.root(), 0));
    f.app.update();
    EXPECT_EQ(order(f), "a 2 b 2 c 1 ");
    click(f.root(), button(f.root(), 0));
    f.app.update();
    EXPECT_EQ(order(f), "c 1 b 2 a 2 ");
    EXPECT_EQ(*sort, (TableSort{0, true}));
    click(f.root(), button(f.root(), 1));
    f.app.update();
    EXPECT_EQ(order(f), "c 1 b 2 a 2 "); // equal rows keep the order of the app
    EXPECT_EQ(*selected, One{0});        // the id, and not the place
}

TEST(Table, TheArrowKeysFollowTheOrder) {
    State<One> selected{std::nullopt};
    State sort{TableSort{.column = 0}};
    Fixture f([=] {
        Table(
           std::vector{0, 1, 2},
           selected,
           columns(),
           {.sort = sort})
           | plain;
    });
    click(f.root(), NSMakePoint(50, 21 + 4 + 10));
    f.app.update();
    EXPECT_EQ(*selected, One{2}); // a
    unichar const down = NSDownArrowFunctionKey;
    [f.window().firstResponder keyDown:key([NSString stringWithCharacters:&down length:1])];
    EXPECT_EQ(*selected, One{0}); // b
}

TEST(Table, ADragMovesTheLineBetweenTwoColumns) {
    State<One> selected{std::nullopt};
    Fixture f([=] {
        Table(
           std::vector{0, 1, 2},
           selected,
           columns())
           | plain;
    });
    auto const widths = [&] {
        return std::vector{
            button(f.root(), 0).frame.size.width,
            button(f.root(), 1).frame.size.width,
        };
    };
    EXPECT_EQ(widths(), (std::vector<double>{200 - 16 - 12 - 60, 60}));
    NSView *handle = find_named(f.root(), "ComposiDragSourceView");
    auto const drag = [&](double by) {
        NSPoint const at = [handle convertPoint:NSMakePoint(4, 5) toView:nil];
        [handle mouseDown:mouse(NSEventTypeLeftMouseDown, at)];
        [handle mouseDragged:mouse(NSEventTypeLeftMouseDragged, NSMakePoint(at.x + by, at.y))];
        f.app.update();
        [handle mouseUp:mouse(NSEventTypeLeftMouseUp, NSMakePoint(at.x + by, at.y))];
        f.app.update();
    };
    drag(-20);
    EXPECT_EQ(widths(), (std::vector<double>{92, 80}));
    drag(100); // stops at the smallest width
    EXPECT_EQ(widths(), (std::vector<double>{122, 50}));
    [f.window() setContentSize:NSMakeSize(300, 100)];
    f.app.update();
    EXPECT_EQ(widths(), (std::vector<double>{222, 50})); // the column without a width takes the rest
}

TEST(Table, ASmallSpaceTakesFromTheLastColumnsFirst) {
    State<One> selected{std::nullopt};
    Fixture f([=] {
        auto const less = [](int, int) {
            return false;
        };
        Table(
           std::vector{0},
           selected,
           {
               {
                   .title = "a",
                   .cell = [](int) {},
                   .width = 100,
                   .less = less,
               },
               {
                   .title = "b",
                   .cell = [](int) {},
                   .width = 100,
                   .less = less,
               },
           })
           | plain;
    });
    EXPECT_EQ(button(f.root(), 0).frame.size.width, 100);
    EXPECT_EQ(button(f.root(), 1).frame.size.width, 200 - 16 - 12 - 100);
    [f.window() setContentSize:NSMakeSize(160, 100)];
    f.app.update();
    EXPECT_EQ(button(f.root(), 0).frame.size.width, 160 - 16 - 12 - 50);
    EXPECT_EQ(button(f.root(), 1).frame.size.width, 50);
}

} // namespace composi::ui

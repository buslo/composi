// List: the selection with the mouse, the keys, and VoiceOver.
#include "fixture.hpp"

#include "../src/accessibility.hpp"
#include "../src/drag_drop.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/query/paged_query.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <numeric>
#include <optional>
#include <stdexcept>
#include <stop_token>
#include <variant>
#include <vector>

namespace composi::ui {
namespace {

using One = std::optional<int>;
using Many = std::vector<int>;

/// 20 high rows without a look. The first one has the id 1.
ListStyle const plain{[](ListStyleConfiguration const &configuration) {
    configuration.row() | Frame{.height = 20};
}};

Many ids(int count) {
    Many all(static_cast<std::size_t>(count));
    std::iota(
       all.begin(),
       all.end(),
       1);
    return all;
}

void press(Fixture &f,
           double y,
           NSEventModifierFlags flags = 0,
           int clicks = 1) {
    NSView *target = [f.root() hitTest:[f.root().superview convertPoint:NSMakePoint(
                                                                           50,
                                                                           y)
                                                               fromView:f.root()]];
    NSPoint const point = [f.root() convertPoint:NSMakePoint(50, y) toView:nil];
    auto const event = [&](NSEventType type) {
        return [NSEvent mouseEventWithType:type location:point modifierFlags:flags timestamp:0 windowNumber:0 context:nil eventNumber:0 clickCount:clicks pressure:1];
    };
    [target mouseDown:event(NSEventTypeLeftMouseDown)];
    [target mouseUp:event(NSEventTypeLeftMouseUp)];
    f.app.update();
}

void type(Fixture &f,
          unichar character,
          NSEventModifierFlags flags = 0) {
    [f.window().firstResponder keyDown:key(
                                          [NSString stringWithCharacters:&character
                                                                  length:1],
                                          flags)];
    f.app.update();
}

} // namespace

TEST(List, APressSelectsARowAndTheArrowKeysMoveTheSelection) {
    State<One> selected{std::nullopt};
    Fixture f([=] {
        List(
           ids(3),
           selected,
           [](int) {},
           {.padding = {0}})
           | plain;
    });
    press(f, 30);
    EXPECT_EQ(*selected, One{2});
    type(f, NSDownArrowFunctionKey);
    EXPECT_EQ(*selected, One{3});
    type(f, NSDownArrowFunctionKey);
    EXPECT_EQ(*selected, One{3});
    type(f, NSHomeFunctionKey);
    EXPECT_EQ(*selected, One{1});
    type(f, NSUpArrowFunctionKey);
    EXPECT_EQ(*selected, One{1});
    selected = One{2}; // the keys go on from the row that the app selects
    f.app.update();
    type(f, NSDownArrowFunctionKey);
    EXPECT_EQ(*selected, One{3});
}

TEST(List, AKeyScrollsToARowThatDoesNotExistYet) {
    State<One> selected{std::nullopt};
    Fixture f([=] {
        List(
           ids(1000),
           selected,
           [](int) {},
           {.padding = {0}})
           | plain;
    });
    NSScrollView *scroll = find<NSScrollView>(f.root());
    press(f, 10);
    type(f, NSEndFunctionKey);
    EXPECT_EQ(*selected, One{1000});
    EXPECT_NEAR(
       scroll.contentView.bounds.origin.y,
       1000 * 20 - 100,
       1);
    type(f, NSUpArrowFunctionKey); // is visible
    EXPECT_NEAR(
       scroll.contentView.bounds.origin.y,
       1000 * 20 - 100,
       1);
    type(f, NSHomeFunctionKey);
    EXPECT_NEAR(
       scroll.contentView.bounds.origin.y,
       0,
       1);
    for (int i = 0; i < 5; ++i) {
        type(f, NSDownArrowFunctionKey);
    }
    EXPECT_NEAR(
       scroll.contentView.bounds.origin.y,
       20,
       1); // only as far as the sixth row needs
}

TEST(List, SelectsMoreThanOneRowWithShiftAndCmd) {
    State<Many> selected{Many{}};
    Fixture f([=] {
        List(
           ids(5),
           selected,
           [](int) {},
           {.padding = {0}})
           | plain;
    });
    press(f, 30);
    press(
       f,
       70,
       NSEventModifierFlagShift);
    EXPECT_EQ(*selected, (Many{2, 3, 4}));
    press(
       f,
       10,
       NSEventModifierFlagShift); // from the same anchor
    EXPECT_EQ(*selected, (Many{1, 2}));
    press(
       f,
       90,
       NSEventModifierFlagCommand);
    EXPECT_EQ(*selected, (Many{1, 2, 5}));
    press(
       f,
       10,
       NSEventModifierFlagCommand);
    EXPECT_EQ(*selected, (Many{2, 5}));
    press(f, 50);
    EXPECT_EQ(*selected, (Many{3}));
    type(
       f,
       NSDownArrowFunctionKey,
       NSEventModifierFlagShift);
    EXPECT_EQ(*selected, (Many{3, 4}));
    type(
       f,
       NSUpArrowFunctionKey,
       NSEventModifierFlagShift);
    type(
       f,
       NSUpArrowFunctionKey,
       NSEventModifierFlagShift);
    EXPECT_EQ(*selected, (Many{2, 3}));
    type(
       f,
       'a',
       NSEventModifierFlagCommand);
    EXPECT_EQ(*selected, ids(5));
}

TEST(List, ADoubleClickAndEnterOpenARow) {
    State<One> selected{std::nullopt};
    auto const opened = std::make_shared<Many>();
    Fixture f([=] {
        List(
           ids(3),
           selected,
           [](int) {},
           {
               .padding = {0},
               .on_open = [=](int id) {
                   opened->push_back(id);
               },
           })
           | plain;
    });
    press(f, 30);
    EXPECT_TRUE(opened->empty());
    press(
       f,
       30,
       0,
       2);
    EXPECT_EQ(*opened, (Many{2}));
    type(f, NSDownArrowFunctionKey);
    type(f, '\r');
    EXPECT_EQ(*opened, (Many{2, 3}));
}

TEST(List, WritesAControlledSelectionOnlyThroughItsFunction) {
    State open{1};
    Fixture f([=] {
        ListSelection<int> const selection{One{*open}, [=](int id) {
                                               open = id * 10;
                                           }};
        List(
           ids(3),
           selection,
           [](int) {},
           {.padding = {0}})
           | plain;
    });
    press(f, 30);
    EXPECT_EQ(*open, 20);
}

TEST(List, KeepsTheFocusWhileANavigationPathShowsTheRow) {
    struct Rows {
        bool operator==(Rows const &) const = default;
    };
    using Route = std::variant<Rows, int>;
    NavigationPath<Route> const path{Rows{}};
    State width{100.0};
    Fixture f([=] {
        NavigationSplitView(
           path,
           width,
           {.min = 60},
           {
               [=](Rows) {
                   auto const open = path.routes();
                   One const row = open.size() > 1 ? One{std::get<int>(open[1])} : std::nullopt;
                   ListSelection<int> const selection{row, [=](int id) {
                                                          path.select(id);
                                                      }};
                   List(
                      ids(3),
                      selection,
                      [](int) {},
                      {.padding = {0}})
                      | plain;
               },
               [](int const &) {
                   Text("details");
               },
           });
    });
    [f.window() setContentSize:NSMakeSize(600, 100)];
    f.app.update();
    press(f, 10);
    type(f, NSDownArrowFunctionKey);
    type(f, NSDownArrowFunctionKey);
    EXPECT_EQ(path.routes(), (std::vector<Route>{Rows{}, 3}));
}

TEST(List, TheUserCanDragARow) {
    State<Many> selected{Many{}};
    Fixture f([=] {
        List(
           ids(5),
           selected,
           [](int) {},
           {
               .padding = {0},
               .around_row = [](int id, Chain row) {
                   return std::move(row) | Draggable{id};
               },
           })
           | plain;
    });
    press(f, 10);
    press(
       f,
       30,
       NSEventModifierFlagShift);
    auto const send = [&](NSEventType type, double y) {
        NSView *target = [f.root() hitTest:[f.root().superview convertPoint:NSMakePoint(
                                                                               50,
                                                                               30)
                                                                   fromView:f.root()]];
        NSPoint const point = [f.root() convertPoint:NSMakePoint(50, y) toView:nil];
        NSEvent *event = [NSEvent mouseEventWithType:type location:point modifierFlags:0 timestamp:0 windowNumber:f.window().windowNumber context:nil eventNumber:77 clickCount:1 pressure:1];
        type == NSEventTypeLeftMouseDown ? [target mouseDown:event] : type == NSEventTypeLeftMouseUp ? [target mouseUp:event]
                                                                                                     : [target mouseDragged:event];
        f.app.update();
    };
    send(NSEventTypeLeftMouseDown, 30);
    EXPECT_EQ(*selected, (Many{1, 2})); // still both
    send(NSEventTypeLeftMouseDragged, 31);
    EXPECT_FALSE(DragSession::is_active());
    send(NSEventTypeLeftMouseDragged, 40);
    EXPECT_TRUE(DragSession::is_active());
    DragSession::end();

    send(NSEventTypeLeftMouseDown, 30);
    send(NSEventTypeLeftMouseUp, 30);
    EXPECT_EQ(*selected, (Many{2}));
}

TEST(List, TheStyleKnowsTheSelectionAndTheFocus) {
    State<One> selected{One{1}};
    ListStyle const marks{[](ListStyleConfiguration const &configuration) {
        Fill(
           Rectangle{},
           !configuration.is_selected ? Color{1, 1, 1} : configuration.is_focused ? Color{1, 0, 0}
                                                                                  : Color{
                                                                                        0,
                                                                                        0,
                                                                                        1,
                                                                                    })
           | Frame{.height = 20};
    }};
    Fixture f([=] {
        List(
           ids(3),
           selected,
           [](int) {},
           {.padding = {0}})
           | marks;
    });
    EXPECT_EQ(Bitmap(f.root()).at(50, 10), (Pixel{0, 0, 255}));
    press(f, 30);
    Bitmap const after(f.root());
    EXPECT_EQ(after.at(50, 10), (Pixel{255, 255, 255}));
    EXPECT_EQ(after.at(50, 30), (Pixel{255, 0, 0}));
}

TEST(List, VoiceOverSelectsARow) {
    State<One> selected{One{1}};
    Fixture f([=] {
        List(
           ids(2),
           selected,
           [](int id) {
               Text(id == 1 ? "one" : "two");
           });
    });
    NSArray *rows = [[f.root() accessibilityChildren].firstObject accessibilityChildren]; // in the scroll area
    ASSERT_GE(rows.count, 2U);
    EXPECT_TRUE([[rows[1] accessibilityRole] isEqual:NSAccessibilityRowRole]);
    EXPECT_TRUE([rows[0] isAccessibilitySelected]);
    EXPECT_FALSE([rows[1] isAccessibilitySelected]);
    EXPECT_TRUE([rows[1] accessibilityPerformPress]);
    f.app.update();
    EXPECT_EQ(*selected, One{2});
}

namespace {

struct Item {
    int id = 0;
    bool operator==(Item const &) const = default;
};

/// The input is the last id of the page before.
struct ListItems {
    static std::vector<Item> run(
       int &,
       int const &,
       std::stop_token) {
        return {};
    }
    static std::optional<int> next(int const &,
                                   std::vector<Item> const &page) {
        return page.back().id < 1000 ? std::optional(page.back().id) : std::nullopt;
    }
};

} // namespace

TEST(LoadMoreRow, LoadsTheNextPageWhenTheUserComesNearIt) {
    QueryClient const client;
    int calls = 0;
    bool works = true;
    client.mock<ListItems>([&](int after) {
        ++calls;
        if (!works) {
            throw std::runtime_error("No connection");
        }
        std::vector<Item> page;
        for (int i = 1; i <= 100; ++i) {
            page.push_back({after + i});
        }
        return page;
    });
    State<One> selected{std::nullopt};
    std::size_t rows = 0;
    std::optional<Failure> failure;
    Fixture f([&] {
        ProvideQueries(client, Component([&] {
                           PagedQuery<ListItems> const items{0};
                           failure = items.more_failure();
                           if (auto const all = items.value()) {
                               rows = all->size();
                               List(
                                  ids(static_cast<int>(rows)),
                                  selected,
                                  [](int) {},
                                  {
                                      .padding = {0},
                                      .footer = [=] {
                                          LoadMoreRow(items);
                                      },
                                  })
                                  | plain;
                           }
                       }));
    });
    f.app.update();
    EXPECT_EQ(rows, 100u);
    EXPECT_EQ(calls, 1);

    press(f, 30);
    type(f, NSEndFunctionKey);
    f.app.update();
    f.app.update();
    EXPECT_EQ(*selected, One{100}); // the last row, and not the footer
    EXPECT_EQ(rows, 200u);
    EXPECT_EQ(calls, 2); // one page, and not all

    works = false;
    type(f, NSEndFunctionKey);
    f.app.update();
    f.app.update();
    EXPECT_EQ(calls, 3); // it does not try again by itself
    EXPECT_EQ(rows, 200u);
    EXPECT_TRUE(failure);
}

} // namespace composi::ui

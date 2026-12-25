// NavigationSplitView: side by side, as a stack, and the change between them.
#include "fixture.hpp"

#include "../src/menu.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/reactive/effect.hpp"
#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <variant>

namespace composi::ui {
namespace {

struct Home {
    bool operator==(Home const &) const = default;
};
struct Item {
    int id = 0;
    bool operator==(Item const &) const = default;
};
using Route = std::variant<Home, Item>;

/// The labels of the window for VoiceOver, with a space after each one.
std::string labels(Fixture &f) {
    std::string all;
    for (id element in [f.root() accessibilityChildren]) {
        NSString *text = [[element accessibilityLabel] length] > 0 ? [element accessibilityLabel] : [element accessibilityValue];
        all += std::string(text.UTF8String != nullptr ? text.UTF8String : "?") + " ";
    }
    return all;
}

void resize(Fixture &f,
            double width) {
    [f.window() setContentSize:NSMakeSize(width, 100)];
    f.app.update();
}

NavigationSplitViewOptions const options{
    .min = 60,
    .max = 100,
    .min_rest = 80,
    .placeholder = [] {
        Text("nothing");
    },
};

NodeBuilder split(NavigationPath<Route> path,
                  State<double> width) {
    return [=] {
        NavigationSplitView(
           path,
           width,
           options,
           {
               [](Home) {
                   Text("list");
               },
               [](Item const &item) {
                   Text("item" + std::to_string(item.id));
               },
           });
    };
}

} // namespace

TEST(NavigationPath, SelectReplacesTheScreensAfterTheFirstOne) {
    NavigationPath<Route> const path{Home{}};
    path.select(Item{1});
    path.push(Item{2});
    auto const before = path.entries();
    path.select(Item{1}); // goes back to it
    EXPECT_EQ(path.routes(), (std::vector<Route>{Home{}, Item{1}}));
    EXPECT_EQ(path.entries()[1].id, before[1].id);
    path.select(Item{3});
    EXPECT_EQ(path.routes(), (std::vector<Route>{Home{}, Item{3}}));
}

TEST(NavigationSplitView, ShowsTheSidebarNextToTheStack) {
    NavigationPath<Route> const path{Home{}};
    State width{70.0};
    Fixture f(split(path, width));
    resize(f, 600);
    EXPECT_EQ(labels(f), "list nothing 70 ");
    path.select(Item{1});
    f.app.update();
    EXPECT_EQ(labels(f), "list item1 70 "); // the first one next to the sidebar has no way back
    EXPECT_FALSE(ShortcutElement::perform(key(@"[", NSEventModifierFlagCommand), f.window()));
    path.push(Item{2});
    f.app.update();
    EXPECT_EQ(labels(f), "list Back item2 70 ");
    EXPECT_TRUE(ShortcutElement::perform(key(@"[", NSEventModifierFlagCommand), f.window()));
    f.app.update();
    EXPECT_EQ(labels(f), "list item1 70 ");
}

TEST(NavigationSplitView, BecomesAStackInASmallWindowBeforeTheUserSeesIt) {
    NavigationPath<Route> const path{Home{}};
    State width{70.0};
    Fixture f(split(path, width));
    resize(f, 600);
    resize(f, 599); // each resize has only one update
    EXPECT_EQ(labels(f), "list ");
    path.select(Item{1});
    f.app.update();
    EXPECT_EQ(labels(f), "Back item1 ");
    resize(f, 600);
    EXPECT_EQ(labels(f), "list item1 70 ");
    resize(f, 599);
    EXPECT_EQ(labels(f), "Back item1 ");
    path.pop();
    f.app.update();
    EXPECT_EQ(labels(f), "list ");
    EXPECT_EQ(*width, 70); // only a drag writes it
}

TEST(NavigationSplitView, EachScreenKeepsItsStateInBothForms) {
    NavigationPath<Route> const path{Home{}};
    path.push(Item{1});
    State width{70.0};
    State filter{""};
    State note{""};
    auto const starts = std::make_shared<int>(0);
    Fixture f([=] {
        NavigationSplitView(
           path,
           width,
           options,
           {
               [=](Home) {
                   Effect([=] {
                       ++*starts;
                   });
                   TextField(filter);
               },
               [=](Item const &) {
                   Effect([=] {
                       ++*starts;
                   });
                   TextField(note);
               },
           });
    });
    resize(f, 600);
    NSView *clip = find_named(
       f.root(),
       "ComposiClipView",
       1);
    NSTextField *second = find<NSTextField>(clip);
    NSTextField *first = find<NSTextField>(find_named(f.root(), "ComposiClipView"));
    ASSERT_NE(first, nil);
    ASSERT_NE(second, nil);
    resize(f, 300);
    EXPECT_EQ(first.window, nil);
    EXPECT_EQ(find<NSTextField>(f.root()), second);
    EXPECT_EQ(clip.frame.size.width, 300);
    resize(f, 600);
    EXPECT_EQ(find<NSTextField>(f.root()), first);
    EXPECT_EQ(second.window, f.window());
    EXPECT_EQ(clip.frame.size.width, 529);
    EXPECT_EQ(*starts, 2);
}

TEST(NavigationSplitView, AHiddenSidebarGivesItsSpaceAway) {
    NavigationPath<Route> const path{Home{}};
    State width{70.0};
    State hidden{true};
    Fixture f([=] {
        NavigationSplitView(
           path,
           width,
           {
               .min = 60,
               .min_rest = 80,
               .hidden = *hidden,
           },
           {
               [](Home) {
                   Text("list");
               },
               [](Item const &) {
                   Text("item");
               },
           });
    });
    resize(f, 600);
    path.select(Item{1});
    f.app.update();
    EXPECT_EQ(labels(f), "item ");
    resize(f, 300); // the stack needs the first screen
    EXPECT_EQ(labels(f), "Back item ");
    path.pop();
    f.app.update();
    EXPECT_EQ(labels(f), "list ");
    resize(f, 600);
    hidden = false;
    f.app.update();
    EXPECT_EQ(labels(f), "list 70 ");
}

TEST(NavigationSplitView, TheAppPicksTheSmallestTierWithBothSides) {
    NavigationPath<Route> const path{Home{}};
    path.push(Item{1});
    State width{70.0};
    Fixture f([=] {
        NavigationSplitView(
           path,
           width,
           {.split_from = SizeTier::Expanded},
           {
               [](Home) {
                   Text("list");
               },
               [](Item const &) {
                   Text("item");
               },
           });
    });
    resize(f, 839);
    EXPECT_EQ(labels(f), "Back item ");
    resize(f, 840);
    EXPECT_EQ(labels(f), "list item 70 ");
}

namespace {

/// The first screen, a list of Item{1}, and the others in the third column.
NodeBuilder three(NavigationPath<Route> path,
                  State<double> width,
                  State<double> list_width,
                  bool hidden = false) {
    return [=] {
        NavigationSplitViewOptions const columns{
            .min = 60,
            .max = 100,
            .min_rest = 80,
            .hidden = hidden,
            .list = NavigationListOptions{
                .width = list_width,
                .min = 100,
                .max = 200,
            },
            .placeholder = [] {
                Text("nothing");
            },
            .detail_placeholder = [] {
                Text("empty");
            },
        };
        NavigationSplitView(
           path,
           width,
           columns,
           {
               [](Home) {
                   Text("list");
               },
               [](Item const &item) {
                   Text("item" + std::to_string(item.id));
               },
           });
    };
}

} // namespace

TEST(NavigationPath, SelectOnReplacesTheScreensAfterAnotherOne) {
    NavigationPath<Route> const path{Home{}};
    path.select_on(Item{1}, Item{2}); // opens both
    EXPECT_EQ(path.routes(), (std::vector<Route>{
                                 Home{},
                                 Item{1},
                                 Item{2},
                             }));
    auto const before = path.entries();
    path.push(Item{3});
    path.select_on(Item{1}, Item{4});
    EXPECT_EQ(path.routes(), (std::vector<Route>{
                                 Home{},
                                 Item{1},
                                 Item{4},
                             }));
    EXPECT_EQ(path.entries()[1].id, before[1].id);
    path.select_on(Item{5}, Item{6});
    EXPECT_EQ(path.routes(), (std::vector<Route>{
                                 Home{},
                                 Item{5},
                                 Item{6},
                             }));
}

TEST(NavigationSplitView, AWideWindowHasThreeColumns) {
    NavigationPath<Route> const path{Home{}};
    State width{70.0};
    State list_width{120.0};
    Fixture f(three(
       path,
       width,
       list_width));
    resize(f, 840);
    EXPECT_EQ(labels(f), "list nothing empty 120 70 ");
    path.select(Item{1});
    f.app.update();
    EXPECT_EQ(labels(f), "list item1 empty 120 70 ");
    path.select_on(Item{1}, Item{2});
    f.app.update();
    EXPECT_EQ(labels(f), "list item1 item2 120 70 ");
    EXPECT_FALSE(ShortcutElement::perform(key(@"[", NSEventModifierFlagCommand), f.window()));
    path.push(Item{3});
    f.app.update();
    EXPECT_EQ(labels(f), "list item1 Back item3 120 70 ");

    resize(f, 839);
    EXPECT_EQ(labels(f), "list Back item3 70 ");
    resize(f, 599);
    EXPECT_EQ(labels(f), "Back item3 ");
    path.pop();
    path.pop();
    f.app.update();
    EXPECT_EQ(labels(f), "Back item1 ");
    resize(f, 840);
    EXPECT_EQ(labels(f), "list item1 empty 120 70 ");
}

TEST(NavigationSplitView, AHiddenSidebarLeavesTwoOfThreeColumns) {
    NavigationPath<Route> const path{Home{}};
    path.select_on(Item{1}, Item{2});
    State width{70.0};
    State list_width{120.0};
    Fixture f(three(
       path,
       width,
       list_width,
       true));
    resize(f, 840);
    EXPECT_EQ(labels(f), "item1 item2 120 ");
}

TEST(NavigationSplitView, EachScreenKeepsItsStateWithOneTwoAndThreeColumns) {
    NavigationPath<Route> const path{Home{}};
    path.select_on(Item{1}, Item{2});
    State width{70.0};
    State list_width{120.0};
    auto const starts = std::make_shared<int>(0);
    Fixture f([=] {
        NavigationSplitView(
           path,
           width,
           {.list = NavigationListOptions{.width = list_width}},
           {
               [=](Home) {
                   Effect([=] {
                       ++*starts;
                   });
               },
               [=](Item const &) {
                   Effect([=] {
                       ++*starts;
                   });
               },
           });
    });
    for (double const size : {840, 700, 500, 840, 500, 700}) {
        resize(f, size);
    }
    EXPECT_EQ(*starts, 3);
}

} // namespace composi::ui

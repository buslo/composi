// NavigationStack, its path, its bar, and the focus after a way back.
#include "fixture.hpp"

#include "../src/focus.hpp"
#include "../src/menu.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/reactive/effect.hpp"
#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <variant>
#include <vector>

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
        NSString *text = [element accessibilityLabel] != nil ? [element accessibilityLabel] : [element accessibilityValue];
        all += std::string(text.UTF8String != nullptr ? text.UTF8String : "?") + " ";
    }
    return all;
}

NodeBuilder stack(NavigationPath<Route> path) {
    return [=] {
        NavigationStack(
           path,
           {
               [](Home) {
                   Text("list");
               },
               [](Item const &item) {
                   Text("item " + std::to_string(item.id)) | NavigationTitle{"Item"};
               },
           });
    };
}

} // namespace

TEST(NavigationPath, HoldsTheOpenScreensAndNeverLosesTheFirstOne) {
    NavigationPath<Route> const path{Home{}};
    path.pop();
    EXPECT_EQ(path.routes(), std::vector<Route>{Home{}});
    path.push(Item{1});
    path.push(Item{1});
    EXPECT_EQ(path.routes(), (std::vector<Route>{
                                 Home{},
                                 Item{1},
                                 Item{1},
                             }));
    EXPECT_EQ(path.current(), Route{Item{1}});
    path.set({});
    EXPECT_EQ(path.routes().size(), 3U);

    auto const before = path.entries();
    path.set({
        Home{},
        Item{1},
        Item{2},
    });
    auto const after = path.entries();
    EXPECT_EQ(after[1].id, before[1].id); // the same screen
    EXPECT_NE(after[2].id, before[2].id);
    path.clear();
    EXPECT_EQ(path.routes(), std::vector<Route>{Home{}});
}

TEST(NavigationStack, ShowsTheLastScreenWithItsTitleAndABackButton) {
    NavigationPath<Route> const path{Home{}};
    Fixture f(stack(path));
    EXPECT_EQ(labels(f), "list ");
    path.push(Item{7});
    f.app.update();
    EXPECT_EQ(labels(f), "Back Item item 7 ");
    click(f.root(), button(f.root()));
    f.app.update();
    EXPECT_EQ(labels(f), "list ");
}

TEST(NavigationStack, TheKeysGoBackOneScreen) {
    NavigationPath<Route> const path{Home{}};
    path.set({
        Home{},
        Item{1},
        Item{2},
    });
    Fixture f(stack(path));
    EXPECT_TRUE(ShortcutElement::perform(key(@"[", NSEventModifierFlagCommand), f.window()));
    f.app.update();
    EXPECT_EQ(labels(f), "Back Item item 1 ");
    EXPECT_TRUE(ShortcutElement::perform(key(@"[", NSEventModifierFlagCommand), f.window()));
    f.app.update();
    EXPECT_FALSE(ShortcutElement::perform(key(@"[", NSEventModifierFlagCommand), f.window()));
    EXPECT_EQ(labels(f), "list ");
}

TEST(NavigationStack, AWayBackFindsTheStateAndTheFocus) {
    NavigationPath<Route> const path{Home{}};
    State text{""};
    State focused{false};
    auto const ends = std::make_shared<std::vector<int>>();
    Fixture f([=] {
        NavigationStack(
           path,
           {
               [=](Home) {
                   TextField(text) | Focused{focused};
               },
               [=](Item const &item) {
                   Effect([=] {
                       return [=] {
                           ends->push_back(item.id);
                       };
                   });
                   Text("item");
               },
           });
    });
    NSTextField *field = find<NSTextField>(f.root());
    [f.window() makeFirstResponder:field];
    f.app.update();
    EXPECT_TRUE(focused.peek());

    path.push(Item{1});
    path.push(Item{2});
    f.app.update();
    f.app.update();
    EXPECT_EQ(field.window, nil);
    EXPECT_FALSE(focused.peek());

    path.clear();
    f.app.update();
    f.app.update();
    EXPECT_EQ(find<NSTextField>(f.root()), field);
    EXPECT_EQ(FocusElement::focused_view(f.window()), field);
    EXPECT_TRUE(focused.peek());
    EXPECT_EQ(ends->size(), 2U); // the other screens are gone
}

TEST(NavigationStack, TheBarFollowsTheContent) {
    NavigationPath<Route> const path{Home{}};
    State name{"One"};
    State other{false};
    State count{0};
    auto const runs = std::make_shared<int>(0);
    Fixture f([=] {
        NavigationStack(
           path,
           {
               [=](Home) {
                   ++*runs;
                   int const now = *count;
                   if (*other) {
                       Text("b") | NavigationTitle{"Other"};
                   } else {
                       Text("a")
                          | NavigationTitle{*name}
                          | NavigationActions{[=] {
                                Text("n" + std::to_string(now));
                            }};
                   }
               },
               [](Item const &) {},
           });
    });
    EXPECT_EQ(labels(f), "One n0 a ");
    EXPECT_LE(*runs, 3); // the actions do not run the content again and again
    name = "Two";
    count = 5;
    f.app.update();
    EXPECT_EQ(labels(f), "Two n5 a ");
    other = true;
    f.app.update();
    EXPECT_EQ(labels(f), "Other b ");
    other = false;
    f.app.update();
    EXPECT_EQ(labels(f), "Two n5 a ");
}

TEST(NavigationStack, AStyleDrawsTheBar) {
    NavigationPath<Route> const path{Home{}};
    path.push(Item{3});
    Fixture f([=] {
        Box(stack(path)) | NavigationStyle{[](NavigationStyleConfiguration const &configuration) {
            Column([=] {
                configuration.screen();
                configuration.back_button([] {
                    Text("<");
                });
            });
        }};
    });
    EXPECT_EQ(labels(f), "item 3 Back ");
}

TEST(NavigationStack, AStyleGetsTheTitleOfTheScreenBefore) {
    NavigationPath<Route> const path{Home{}};
    path.push(Item{1});
    State name{"One"};
    Fixture f([=] {
        Box([=] {
            NavigationStack(
               path,
               {
                   [=](Home) {
                       Text("list") | NavigationTitle{*name};
                   },
                   [](Item const &) {
                       Text("item") | NavigationTitle{"Item"};
                   },
               });
        }) | NavigationStyle{[](NavigationStyleConfiguration const &configuration) {
            Column([=] {
                Text(configuration.has_previous_title ? "<" : "-");
                configuration.previous_title();
                Text(configuration.has_title ? "|" : "-");
                configuration.title();
                configuration.screen();
            });
        }};
    });
    EXPECT_EQ(labels(f), "< One | Item item ");
    name = "Two"; // the screen below still runs
    f.app.update();
    EXPECT_EQ(labels(f), "< Two | Item item ");
    path.push(Item{2});
    f.app.update();
    EXPECT_EQ(labels(f), "< Item | Item item ");
    path.clear();
    f.app.update();
    EXPECT_EQ(labels(f), "- | Two list ");
}

TEST(NavigationStack, ATitleCanBeContent) {
    NavigationPath<Route> const path{Home{}};
    State count{1};
    Fixture f([=] {
        NavigationStack(
           path,
           {
               [=](Home) {
                   Text("list") | NavigationTitle{[=] {
                       Text("Inbox");
                       Text(std::to_string(*count));
                   }};
               },
               [](Item const &) {
                   Text("item") | NavigationTitle{""};
               },
           })
           | NavigationStyle::LargeTitle.with(Transition{.animation = {.duration = 0}});
    });
    EXPECT_EQ(labels(f), "Inbox 1 list ");
    count = 2;
    f.app.update();
    EXPECT_EQ(labels(f), "Inbox 2 list ");
    path.push(Item{1});
    f.app.update();
    EXPECT_EQ(labels(f), "Back item "); // the label of the button, and no title
}

TEST(NavigationStack, TheLargeTitleStyleHasAllTheParts) {
    NavigationPath<Route> const path{Home{}};
    path.push(Item{3});
    Fixture f([=] {
        Box(stack(path)) | NavigationStyle::LargeTitle.with(Transition{.animation = {.duration = 0}});
    });
    EXPECT_EQ(labels(f), "Back Item item 3 ");
    click(f.root(), button(f.root()));
    f.app.update();
    EXPECT_EQ(labels(f), "list ");
}

TEST(NavigationStyle, WithChangesOnlyTheMotion) {
    NavigationStyle const style = NavigationStyle::Bar.with(Transition{.offset = {0, 40}});
    EXPECT_EQ(style.transition().top.enter.offset.y, 40);
    EXPECT_EQ(style.transition().top.exit.offset.y, 40);
    EXPECT_EQ(style.transition().below.exit.animation.duration, 0);
    EXPECT_EQ(style.identity(), NavigationStyle::Bar.identity());
    EXPECT_EQ(NavigationStyle::Bar.transition().top.enter.offset_fraction.x, 1);

    NavigationStyle const other = style.with(AsymmetricTransition{
        .enter = {.scale = 0.5},
        .exit = {.scale = 2},
    });
    EXPECT_EQ(other.transition().top.enter.scale, 0.5);
    EXPECT_EQ(other.transition().top.exit.scale, 2);
}

TEST(TabView, APageGetsItsFocusBack) {
    State page{0};
    State text{""};
    Fixture f([=] {
        TabView(
           page,
           {
               {
                   0,
                   "a",
                   "",
                   [=] {
                       TextField(text);
                   },
               },
               {
                   1,
                   "b",
                   "",
                   [] {
                       Text("b");
                   },
               },
           });
    });
    NSTextField *field = find<NSTextField>(f.root());
    [f.window() makeFirstResponder:field];
    page = 1;
    f.app.update();
    page = 0;
    f.app.update();
    EXPECT_EQ(FocusElement::focused_view(f.window()), field);
}

} // namespace composi::ui

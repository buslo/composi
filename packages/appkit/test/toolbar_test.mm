// Toolbar and SearchField.
#include "fixture.hpp"

#include "../src/menu.hpp"

#include "composi/ui/widgets.hpp"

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
using Route = std::variant<Home>;

/// Each button is 30 x 20, with 2 between two of them.
ToolbarStyle const plain{[](ToolbarStyleConfiguration const &) {
    Fill(Rectangle{}, {}) | Frame{30, 20};
}};

/// Only the actions of the bar.
NavigationStyle const bar{[](NavigationStyleConfiguration const &configuration) {
    Column([=] {
        if (configuration.has_actions) {
            configuration.actions();
        }
        if (configuration.has_search) {
            configuration.search();
        }
        configuration.screen();
    });
}};

std::string names(NSView *root) {
    std::string all;
    for (id element in [root accessibilityChildren]) {
        all += std::string([[element accessibilityLabel] UTF8String]) + " ";
    }
    return all;
}

void resize(Fixture &f,
            double width) {
    [f.window() setContentSize:NSMakeSize(width, 100)];
    f.app.update();
}

bool press(Fixture &f,
           NSString *text,
           NSEventModifierFlags flags = NSEventModifierFlagCommand) {
    bool const done = ShortcutElement::perform(key(text, flags), f.window());
    f.app.update();
    return done;
}

} // namespace

TEST(Toolbar, TheLastItemsMoveIntoAMenu) {
    NavigationPath<Route> const path{Home{}};
    State<std::vector<std::string>> titles{std::vector<std::string>{
        "a",
        "b",
        "c",
        "d",
    }};
    auto const ran = std::make_shared<std::string>();
    Fixture f([=] {
        NavigationStack(
           path,
           {[=](Home) {
               std::vector<ToolbarItem> items;
               for (std::string const &title : *titles) {
                   items.push_back({
                       .title = title,
                       .action = [=] {
                           *ran += title;
                       },
                       .shortcut = Shortcut{title},
                   });
               }
               Box([] {}) | Toolbar{items};
           }})
           | bar
           | plain;
    });
    EXPECT_EQ(names(f.root()), "a b c d ");
    resize(f, 126); // exactly four
    EXPECT_EQ(names(f.root()), "a b c d ");
    resize(f, 125); // each resize has only one update
    EXPECT_EQ(names(f.root()), "a b More ");
    resize(f, 70);
    EXPECT_EQ(names(f.root()), "a More ");
    EXPECT_TRUE(press(f, @"d")); // is in the menu
    EXPECT_TRUE(press(f, @"a"));
    EXPECT_EQ(*ran, "da");

    click(f.root(), NSMakePoint(32 + 15, 10));
    f.app.update();
    EXPECT_NE(f.front_root(), f.root());
    unichar const down = NSDownArrowFunctionKey;
    [f.front_window().firstResponder keyDown:key([NSString stringWithCharacters:&down length:1])];
    [f.front_window().firstResponder keyDown:key(@"\r")];
    f.app.update();
    EXPECT_EQ(*ran, "dab");
    EXPECT_EQ(f.front_root(), f.root());

    titles = std::vector<std::string>{"x", "y"};
    f.app.update();
    EXPECT_EQ(names(f.root()), "x y ");
    resize(f, 200);
    titles = std::vector<std::string>{
        "a",
        "b",
        "c",
        "d",
    };
    f.app.update();
    EXPECT_EQ(names(f.root()), "a b c d ");
}

TEST(SearchField, HasTheKeysOfASearch) {
    NavigationPath<Route> const path{Home{}};
    State text{""};
    Fixture f([=] {
        NavigationStack(
           path,
           {[=](Home) {
               Box([] {}) | Searchable{text};
           }})
           | bar;
    });
    NSTextField *field = find<NSTextField>(f.root());
    ASSERT_NE(field, nil);
    [f.window() makeFirstResponder:nil];
    f.app.update();
    EXPECT_FALSE(press(
       f,
       @"\x1b",
       0));
    EXPECT_TRUE(press(f, @"f"));
    EXPECT_NE(field.currentEditor, nil);
    text = "word";
    f.app.update();
    EXPECT_TRUE(press(
       f,
       @"\x1b",
       0));
    EXPECT_EQ(*text, "");
    EXPECT_NE(field.currentEditor, nil);
    EXPECT_FALSE(press(
       f,
       @"\x1b",
       0)); // Escape is for something else again
}

} // namespace composi::ui

// UndoHistory and Undoable, with the Edit menu of AppKit.
#include "fixture.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <optional>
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

/// Chooses an item of the Edit menu, as AppKit does. Returns its title, or an empty text if it is gray.
std::string choose(Fixture &f,
                   SEL action) {
    NSMenuItem *item = [[NSMenuItem alloc] initWithTitle:@"?" action:action keyEquivalent:@""];
    if (![f.window() validateMenuItem:item]) {
        return "";
    }
    [f.window() tryToPerform:action with:item];
    f.app.update();
    return item.title.UTF8String;
}

} // namespace

TEST(UndoHistory, GoesBackAndForward) {
    State number{1};
    NavigationPath<Route> const path{Home{}};
    UndoHistory const history;
    history.run(
       "Nothing",
       {number, path},
       [] {});
    EXPECT_FALSE(history.can_undo());

    history.run(
       "Open",
       {number, path},
       [&] {
           number = 2;
           path.push(Item{2});
       });
    history.run(
       "Count",
       {number},
       [&] {
           number = 3;
       });
    EXPECT_EQ(history.undo_name(), "Count");
    history.undo();
    EXPECT_EQ(*number, 2);
    EXPECT_EQ(history.redo_name(), "Count");
    history.undo();
    EXPECT_EQ(*number, 1);
    EXPECT_EQ(path.current(), Route{Home{}});
    EXPECT_FALSE(history.can_undo());
    history.redo();
    EXPECT_EQ(*number, 2);
    EXPECT_EQ(path.current(), Route{Item{2}});

    history.run(
       "Other",
       {number},
       [&] {
           number = 9;
       }); // removes the step that was next
    EXPECT_FALSE(history.can_redo());
    history.clear();
    EXPECT_FALSE(history.can_undo());
}

TEST(UndoHistory, AFunctionKeepsTheOtherChanges) {
    State<std::vector<int>> all{std::vector{1, 2}};
    UndoHistory const history;
    history.run(
       "Add",
       [=] {
           auto next = all.peek();
           next.push_back(3);
           all = next;
       },
       [=] {
           auto next = all.peek();
           std::erase(next, 3);
           all = next;
       });
    all = std::vector{1, 2, 3, 4}; // not in the history
    history.undo();
    EXPECT_EQ(*all, (std::vector{1, 2, 4}));
    history.redo();
    EXPECT_EQ(*all, (std::vector{1, 2, 4, 3}));
}

TEST(UndoHistory, KeepsOneHundredSteps) {
    State number{0};
    UndoHistory const history;
    for (int i = 1; i <= 105; ++i) {
        history.run(
           "Count",
           {number},
           [&] {
               number = i;
           });
    }
    while (history.can_undo()) {
        history.undo();
    }
    EXPECT_EQ(*number, 5);
}

TEST(Undoable, TheEditMenuHasTheNameOfTheStep) {
    State number{1};
    State text{""};
    State open{false};
    UndoHistory const history;
    Fixture f([=] {
        Column([=] {
            Text(std::to_string(*number));
            TextField(text);
        }) | Undoable{history}
           | Sheet{open, [] {
                       Text("Front");
                   }};
    });
    [f.window() makeFirstResponder:nil];
    EXPECT_EQ(choose(f, @selector(undo:)), "");
    history.run(
       "Count",
       {number},
       [&] {
           number = 2;
       });
    f.app.update();
    EXPECT_EQ(choose(f, @selector(undo:)), "Undo Count");
    EXPECT_EQ(*number, 1);
    EXPECT_EQ(choose(f, @selector(redo:)), "Redo Count");
    EXPECT_EQ(*number, 2);

    // A text input has its own undo.
    [f.window() makeFirstResponder:find<NSTextField>(f.root())];
    EXPECT_EQ(choose(f, @selector(undo:)), "");
    [f.window().firstResponder insertText:@"word"];
    [NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.01]]; // Undo puts one event in one step
    EXPECT_NE(choose(f, @selector(undo:)), "");
    EXPECT_EQ(*text, "");
    EXPECT_EQ(*number, 2);
    [f.window() makeFirstResponder:nil];

    open = true; // the history is behind the dialog
    f.app.update();
    EXPECT_EQ(choose(f, @selector(undo:)), "");
    EXPECT_EQ(*number, 2);
}

} // namespace composi::ui

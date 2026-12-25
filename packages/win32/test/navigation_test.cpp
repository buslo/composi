// NavigationStack, and the focus after a way back.
#include "fixture.hpp"

#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <variant>

namespace composi::ui {
namespace {

struct List {
    bool operator==(List const &) const = default;
};
struct Item {
    int id = 0;
    bool operator==(Item const &) const = default;
};
using Route = std::variant<List, Item>;

} // namespace

TEST(NavigationStack, AltLeftGoesBackAndTheInputGetsItsFocusBack) {
    NavigationPath<Route> const path{List{}};
    State text{""};
    State other{""};
    State focused{true};
    Fixture f([=] {
        NavigationStack(path, {
                                  [=](List) { TextField(text) | Focused{focused}; },
                                  [=](Item const &) { TextField(other); },
                              });
    });
    Visual *input = f.window().focused();
    ASSERT_NE(input, nullptr);

    path.push(Item{1});
    f.app.update();
    EXPECT_EQ(f.window().focused(), nullptr);
    EXPECT_FALSE(focused.peek());
    f.key({.key = kTabKey}); // the back button
    f.key({.key = kTabKey}); // the input, which must not take the key
    EXPECT_TRUE(f.key({.key = kLeftKey, .option = true}, VK_LEFT));
    EXPECT_EQ(path.current(), Route{List{}});
    EXPECT_EQ(f.window().focused(), input);
    EXPECT_TRUE(focused.peek());
}

} // namespace composi::ui

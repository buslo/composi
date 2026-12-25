// The focus as a State, with the real first responder of a window.
#include "fixture.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <optional>
#include <string>

namespace composi::ui {
namespace {

enum class Field {
    Name,
    Mail
};

/// True if the subview with this index has the focus. The editor of a text field is a subview of the field.
bool has_focus(Fixture &f,
               NSUInteger index) {
    NSResponder *responder = f.window().firstResponder;
    return [responder isKindOfClass:NSView.class] && responder != f.root() && [static_cast<NSView *>(responder) isDescendantOf:f.root().subviews[index]];
}

} // namespace

TEST(Focus, AStateMovesTheFocus) {
    State text{""};
    State focused{false};
    Fixture f([=] {
        TextField(text) | Focused{focused};
    });
    EXPECT_FALSE(has_focus(f, 0));
    focused = true;
    f.app.update();
    EXPECT_TRUE(has_focus(f, 0));
    focused = false;
    f.app.update();
    EXPECT_FALSE(has_focus(f, 0));
}

TEST(Focus, TheUserWritesTheState) {
    State text{""};
    State focused{false};
    Fixture f([=] {
        TextEditor(text) | Focused{focused};
    });
    [f.window() makeFirstResponder:static_cast<NSScrollView *>(f.root().subviews[0]).documentView];
    EXPECT_TRUE(*focused);
    f.app.update();
    EXPECT_TRUE(has_focus(f, 0));
    [f.window() makeFirstResponder:nil];
    EXPECT_FALSE(*focused);
}

TEST(Focus, OneStateForTwoInputs) {
    State text{""};
    State<std::optional<Field>> focus{Field::Mail};
    Fixture f([=] {
        Column([=] {
            TextField(text) | Focused{focus, Field::Name};
            TextField(text) | Focused{focus, Field::Mail};
        });
    });
    EXPECT_TRUE(has_focus(f, 1));

    focus = Field::Name;
    f.app.update();
    EXPECT_TRUE(has_focus(f, 0));
    f.app.update(); // the writes from the change itself
    EXPECT_EQ(*focus, Field::Name);

    [f.window() makeFirstResponder:f.root().subviews[1]];
    EXPECT_EQ(*focus, Field::Mail);
    f.app.update();
    EXPECT_TRUE(has_focus(f, 1));

    focus = std::nullopt;
    f.app.update();
    EXPECT_FALSE(has_focus(f, 0) || has_focus(f, 1));
}

TEST(Focus, TheOtherStateBecomesFalse) {
    State text{""};
    State first{true};
    State second{false};
    Fixture f([=] {
        Column([=] {
            TextField(text) | Focused{first};
            TextField(text) | Focused{second};
        });
    });
    second = true;
    f.app.update();
    f.app.update();
    EXPECT_FALSE(*first);
    EXPECT_TRUE(*second);
    EXPECT_TRUE(has_focus(f, 1));
}

TEST(Focus, ANewInputTakesTheFocusOfTheOldOne) {
    State id{1};
    State text{""};
    State focused{true};
    Component const input([=](int) {
        TextEditor(text) | Focused{focused};
    });
    Fixture f([=] {
        Keyed(
           *id,
           input,
           0);
    });
    NSView *old = f.root().subviews[0];
    id = 2;
    f.app.update();
    f.app.update();
    EXPECT_NE(f.root().subviews[0], old);
    EXPECT_TRUE(has_focus(f, 0));
    EXPECT_TRUE(*focused);
}

TEST(Focus, WithoutAnInputTheStateGoesBackToFalse) {
    State focused{true};
    Fixture f([=] {
        Text("x") | Focused{focused};
    });
    f.app.update();
    EXPECT_FALSE(*focused);
}

TEST(Focus, AChangeDoesNotRunTheCaller) {
    State text{""};
    State focused{false};
    int runs = 0;
    Fixture f([=, &runs] {
        ++runs;
        TextField(text) | Focused{focused};
    });
    focused = true;
    f.app.update();
    EXPECT_TRUE(has_focus(f, 0));
    EXPECT_EQ(runs, 1);
}

} // namespace composi::ui

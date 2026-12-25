// The text inputs, with the real AppKit editors.
#include "../src/menu.hpp"
#include "fixture.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <string>

namespace composi::ui {
namespace {

NSTextField *field(Fixture &f) {
    return static_cast<NSTextField *>(f.root().subviews[0]);
}
NSTextView *editor(Fixture &f) {
    return static_cast<NSTextView *>(static_cast<NSScrollView *>(f.root().subviews[0]).documentView);
}

/// Gives the focus to the input, and returns the view that gets the keys.
NSTextView *focus(Fixture &f,
                  NSView *input) {
    [f.window() makeFirstResponder:input];
    return static_cast<NSTextView *>(f.window().firstResponder);
}

void type(NSTextView *view,
          NSString *text) {
    [view insertText:text replacementRange:NSMakeRange(NSNotFound, 0)];
}

} // namespace

TEST(TextField, TheTextGoesToTheStateAndBack) {
    State text{"a"};
    Fixture f([=] {
        TextField(text);
    });
    EXPECT_STREQ(field(f).stringValue.UTF8String, "a");

    NSTextView *keys = focus(f, field(f));
    keys.selectedRange = NSMakeRange(0, 0);
    type(keys, @"é");
    EXPECT_EQ(*text, "éa");
    f.app.update();
    EXPECT_EQ(keys.selectedRange.location, 1u); // the update does not move the cursor

    text = "new";
    f.app.update();
    EXPECT_STREQ(field(f).stringValue.UTF8String, "new");
    EXPECT_EQ(f.window().firstResponder, keys);
}

TEST(TextField, AChangeRunsOnlyTheReaders) {
    State text{""};
    int runs = 0;
    Fixture f([=, &runs] {
        ++runs;
        TextField(text);
    });
    type(focus(f, field(f)), @"abc");
    f.app.update();
    EXPECT_EQ(runs, 1);
}

TEST(TextField, EnterSubmitsAndCanClearTheText) {
    State text{""};
    std::string sent;
    Fixture f([=, &sent] {
        TextField(
           text,
           {.on_submit = [=, &sent] {
               sent = *text;
               text = "";
           }});
    });
    NSTextView *keys = focus(f, field(f));
    type(keys, @"hi");
    [keys doCommandBySelector:@selector(insertNewline:)]; // without an update after the last key
    EXPECT_EQ(sent, "hi");
    EXPECT_STREQ(field(f).stringValue.UTF8String, "");
    f.app.update();
    EXPECT_EQ(*text, "");
    EXPECT_EQ(f.window().firstResponder, keys); // the field keeps the focus
}

TEST(TextField, HasTheFontOfTheModifiersAndNoDecoration) {
    State text{"a"};
    Fixture f([=] {
        TextField(text)
           | Font{.size = 30}
           | Foreground{{1, 0, 0}};
    });
    EXPECT_EQ(field(f).font.pointSize, 30);
    EXPECT_EQ(field(f).textColor.redComponent, 1);
    EXPECT_GT(field(f).frame.size.height, 30);
    EXPECT_FALSE(field(f).bordered);
    EXPECT_FALSE(field(f).drawsBackground);
    EXPECT_EQ(field(f).focusRingType, NSFocusRingTypeNone);
}

TEST(TextEditor, FillsTheSpaceOrFollowsItsText) {
    State text{""};
    Fixture fill([=] {
        TextEditor(text);
    });
    EXPECT_TRUE(NSEqualSizes(fill.root().subviews[0].frame.size, NSMakeSize(200, 100)));
    EXPECT_GT(editor(fill).frame.size.height, 90); // a click below the text goes to the text. AppKit takes a few points away

    Fixture f([=] {
        TextEditor(text, {.max_lines = 3});
    });
    auto const height = [&](std::string const &value) {
        text = value;
        f.app.update();
        return f.root().subviews[0].frame.size.height;
    };
    double const one = height("");
    EXPECT_EQ(height("a"), one);
    EXPECT_NEAR(
       height("a\n"),
       one * 2,
       1); // the empty line has the cursor
    EXPECT_NEAR(
       height("many words that do not fit on one line"),
       one * 2,
       1);
    EXPECT_NEAR(
       height("1\n2\n3\n4\n5"),
       one * 3,
       1);
    EXPECT_NEAR(
       editor(f).frame.size.height,
       one * 5,
       2); // the rest scrolls
    EXPECT_EQ(height("a"), one);
}

TEST(TextEditor, EnterSubmitsOnlyWithAFunction) {
    State text{""};
    Fixture plain([=] {
        TextEditor(text);
    });
    NSTextView *keys = focus(plain, editor(plain));
    type(keys, @"a");
    [keys doCommandBySelector:@selector(insertNewline:)];
    EXPECT_EQ(*text, "a\n");

    int sent = 0;
    Fixture f([=, &sent] {
        TextEditor(
           text,
           {.on_submit = [&sent] {
               ++sent;
           }});
    });
    [focus(f, editor(f)) doCommandBySelector:@selector(insertNewline:)];
    EXPECT_EQ(sent, 1);
    EXPECT_EQ(*text, "a\n");
}

TEST(TextField, AnUndoWritesTheState) {
    State text{""};
    Fixture f([=] {
        TextField(text);
    });
    [f.window() makeFirstResponder:field(f)];
    auto *editor = static_cast<NSTextView *>(f.window().firstResponder);
    type(editor, @"hello");
    [NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.01]]; // Undo puts one event in one step
    f.app.update();
    [editor.undoManager undo];
    EXPECT_EQ(*text, "");
    f.app.update();
    [editor.undoManager redo];
    EXPECT_EQ(*text, "hello");
}

TEST(TextEditor, UndoBelongsToOneState) {
    State first{""};
    State second{"other"};
    State use_first{true};
    Fixture f([=] {
        TextEditor(*use_first ? first : second);
    });
    NSTextView *keys = focus(f, editor(f));
    type(keys, @"hello");
    f.app.update();
    [NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.01]]; // Undo puts one event in one step
    first = "";
    f.app.update();
    EXPECT_STREQ(keys.string.UTF8String, "");
    [keys.undoManager undo];
    EXPECT_EQ(*first, "hello");

    use_first = false;
    f.app.update();
    EXPECT_STREQ(keys.string.UTF8String, "other");
    EXPECT_FALSE(keys.undoManager.canUndo);
    EXPECT_EQ(*first, "hello");
    EXPECT_EQ(*second, "other");
}

TEST(SelectableText, IsAsLargeAsItsTextAndWraps) {
    State text{"a"};
    Fixture f([=] {
        SelectableText(*text) | kWindow;
    });
    auto *view = static_cast<NSTextView *>(f.root().subviews[0]);
    double const line = view.frame.size.height;
    EXPECT_LT(view.frame.size.width, 20);
    text = "a text that is too long for one line of this small window";
    f.app.update();
    EXPECT_LE(view.frame.size.width, 200);
    EXPECT_EQ(view.frame.size.height, 2 * line);
}

TEST(SelectableText, KeepsTheSelectionButTakesNoTextAndNoTab) {
    State size{13.0};
    int clicks = 0;
    Fixture f([=, &clicks] {
        Column([=, &clicks] {
            SelectableText("some text") | Font{.size = *size};
            Button("OK", [&clicks] {
                ++clicks;
            }) | Shortcut{
                .key = kReturnKey,
                .command = false,
            };
        });
    });
    auto *view = static_cast<NSTextView *>(f.root().subviews[0]);
    EXPECT_FALSE(view.canBecomeKeyView);
    [f.window() makeFirstResponder:view];
    view.selectedRange = NSMakeRange(5, 4);
    type(view, @"x");
    EXPECT_STREQ(view.string.UTF8String, "some text");
    size = 20;
    f.app.update();
    EXPECT_EQ(view.selectedRange.location, 5u);
    EXPECT_EQ(view.selectedRange.length, 4u);
    EXPECT_TRUE(ShortcutElement::perform(key(@"\r"), f.window())); // it is not an input
    EXPECT_EQ(clicks, 1);
}

} // namespace composi::ui

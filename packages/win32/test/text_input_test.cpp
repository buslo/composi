// The inputs, which use the RichEdit of Windows without a window.
#include "fixture.hpp"

#include "text_input.hpp"

#include "composi/reactive/state.hpp"

#include <string>

namespace composi::ui {

TEST(TextField, TheTextGoesToTheStateAndBack) {
    State<std::string> text{"a"};
    Fixture f([=] {
        TextField(text);
    });
    auto *field = f.all<TextBoxElement>().at(0);
    EXPECT_EQ(field->text(), L"a");
    f.click({100, 50});
    EXPECT_EQ(f.window().focused(), field);
    f.key({.key = kEndKey}, VK_END);
    f.type(L"b\u00E9");
    EXPECT_EQ(text.peek(), "ab\u00E9");
    text = "new";
    f.app.update();
    EXPECT_EQ(field->text(), L"new");
}

TEST(TextField, TheKeysEditTheText) {
    State<std::string> text{""};
    Fixture f([=] {
        TextField(text);
    });
    f.click({100, 50});
    f.type(L"one two");
    f.key({.key = kBackspaceKey}, VK_BACK);
    f.type(L"\b"); // Windows sends both messages
    std::string const shorter = text.peek();
    EXPECT_TRUE(shorter == "one tw" || shorter == "one t") << shorter;
    f.key({.key = kHomeKey}, VK_HOME);
    f.key({.key = kDeleteKey}, VK_DELETE);
    EXPECT_EQ(text.peek(), shorter.substr(1));
}

TEST(TextField, EnterSubmitsAndCanClearTheText) {
    State<std::string> text{""};
    std::string sent;
    Fixture f([&] {
        TextField(
           text,
           {.on_submit = [&] {
               sent += text.peek() + ";";
               text = "";
           }});
    });
    f.click({100, 50});
    f.type(L"hi");
    f.key({.key = kReturnKey}, VK_RETURN);
    f.type(L"\r");
    EXPECT_EQ(sent, "hi;");
    EXPECT_EQ(f.all<TextBoxElement>()[0]->text(), L"");
    EXPECT_EQ(text.peek(), "");
}

TEST(TextField, IsOneLineHigh) {
    State<std::string> text{"a"};
    Fixture f([=] {
        TextField(text) | Font{.size = 13};
    });
    double const height = f.all<TextBoxElement>()[0]->rect().size.height;
    EXPECT_GT(height, 13);
    EXPECT_LT(height, 24);
}

TEST(SecureField, WritesTheStateAndHidesTheText) {
    State<std::string> text{""};
    Fixture f([=] {
        SecureField(text);
    });
    f.click({100, 50});
    f.type(L"secret");
    EXPECT_EQ(text.peek(), "secret");
    EXPECT_EQ(f.all<TextBoxElement>()[0]->kind(), TextBoxElement::Kind::Secure);
}

TEST(TextEditor, EnterMakesALineOnlyWithoutASubmit) {
    State<std::string> plain{""};
    State<std::string> chat{""};
    int sent = 0;
    Fixture f([&] {
        Column([&] {
            TextEditor(plain) | Frame{.height = 40};
            TextEditor(
               chat,
               {.on_submit = [&] {
                   ++sent;
               }})
               | Frame{.height = 40};
        });
    });
    auto const editors = f.all<TextBoxElement>();
    f.window().set_focus(editors[0]);
    f.type(L"a");
    f.key({.key = kReturnKey}, VK_RETURN);
    f.type(L"\rb");
    EXPECT_EQ(plain.peek(), "a\nb");
    f.window().set_focus(editors[1]);
    f.type(L"a");
    f.key({.key = kReturnKey}, VK_RETURN);
    EXPECT_EQ(sent, 1);
    EXPECT_EQ(chat.peek(), "a");
}

TEST(TextEditor, FollowsItsTextUpToALimit) {
    State<std::string> text{"a"};
    Fixture f([=] {
        TextEditor(text, {.max_lines = 3});
    });
    auto const height = [&] {
        return f.all<TextBoxElement>()[0]->rect().size.height;
    };
    double const one = height();
    text = "a\nb";
    f.app.update();
    double const two = height();
    EXPECT_GT(two, one * 1.7);
    text = "a\nb\nc\nd\ne\nf";
    f.app.update();
    EXPECT_GT(height(), two * 1.3);
    EXPECT_LT(height(), one * 3.5);
}

TEST(TextEditor, UndoBelongsToOneState) {
    State<bool> second{false};
    State<std::string> a{"first"};
    State<std::string> b{"second"};
    Fixture f([=] {
        TextEditor(*second ? b : a);
    });
    auto *editor = f.all<TextBoxElement>()[0];
    f.window().set_focus(editor);
    f.type(L"x");
    second = true;
    f.app.update();
    EXPECT_EQ(f.all<TextBoxElement>()[0]->text(), L"second");
    SendMessageW(
       f.window().handle(),
       WM_UNDO,
       0,
       0);
    f.app.update();
    EXPECT_EQ(b.peek(), "second");
}

TEST(SelectableText, IsAsLargeAsItsTextAndWraps) {
    Fixture f([] {
        Column([] {
            SelectableText("one");
            SelectableText("one two three four five six") | Frame{.width = 60};
        });
    });
    auto const texts = f.all<TextBoxElement>();
    EXPECT_GT(texts[0]->rect().size.height, 10);
    EXPECT_LT(texts[0]->rect().size.width, 60);
    EXPECT_GT(texts[1]->rect().size.height, 2.5 * texts[0]->rect().size.height);
}

TEST(SelectableText, TheControlBreaksTheLinesThatWereMeasured) {
    State<double> width{40};
    Fixture f([=] {
        Column([=] {
            SelectableText("one");
            SelectableText("The quick brown fox jumps over the lazy dog, and then it sleeps.\n\nA second paragraph (with some signs) - e.g. 1,000.50!") | Frame{.width = *width};
        });
    });
    double const line = f.all<TextBoxElement>()[0]->rect().size.height;
    EXPECT_EQ(f.all<TextBoxElement>()[0]->line_count(), 1);
    for (int points = 60; points <= 400; points += 7) {
        width = points;
        f.app.update();
        auto const *text = f.all<TextBoxElement>()[1];
        EXPECT_NEAR(text->rect().size.height / line, text->line_count(), 0.6) << points;
    }
}

TEST(SelectableText, TakesNoTextAndNoTab) {
    Fixture f([] {
        SelectableText("one");
    });
    auto *text = f.all<TextBoxElement>()[0];
    f.key({.key = kTabKey});
    EXPECT_EQ(f.window().focused(), nullptr);
    f.window().set_focus(text);
    f.type(L"x");
    EXPECT_EQ(text->text(), L"one");
}

} // namespace composi::ui

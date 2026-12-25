// KeptAlive, and the TabView that uses it.
#include "fixture.hpp"

#include "presentation.hpp"

#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <cstddef>

namespace composi::ui {
namespace {

enum class Page {
    One,
    Two
};

/// The bar is 20 high, and the pages are below it.
TabViewStyle const plain{[](TabViewStyleConfiguration const &configuration) {
    Column([=] {
        Row([=] {
            for (std::size_t i = 0; i < configuration.tabs.size(); ++i) {
                configuration.tab(i, [] {
                    Fill(Rectangle{}, {}) | Frame{100, 20};
                });
            }
        });
        configuration.pages();
    });
}};

} // namespace

TEST(KeptAlive, AHiddenElementGetsNoClickAndLosesTheFocus) {
    State hidden{false};
    State clicks{0};
    State focused{true};
    State text{""};
    Fixture f([=] {
        Column([=] {
            Fill(Rectangle{}, {})
               | Frame{200, 50}
               | OnClick{[=] {
                     clicks = *clicks + 1;
                 }};
            TextField(text)
               | Focused{focused}
               | Frame{200, 50};
        }) | KeptAlive{.hidden = *hidden};
    });
    f.click({100, 25});
    EXPECT_EQ(clicks.peek(), 1);
    focused = true;
    f.app.update();
    ASSERT_NE(f.window().focused(), nullptr);

    hidden = true;
    f.app.update();
    EXPECT_EQ(f.window().focused(), nullptr);
    EXPECT_FALSE(focused.peek());
    f.click({100, 25});
    EXPECT_EQ(clicks.peek(), 1);

    hidden = false;
    f.app.update();
    f.click({100, 25});
    EXPECT_EQ(clicks.peek(), 2);
}

TEST(KeptAlive, AnOverlayHidesAndComesBack) {
    for (bool const dialog : {false, true}) {
        State hidden{false};
        State open{true};
        Fixture f([=] {
            Chain base = Text("a");
            NodeBuilder const content = [] {
                Text("b");
            };
            (dialog ? std::move(base) | Sheet{
                          open,
                          content,
                      }
                    : std::move(base) | Popover{open, content})
               | KeptAlive{.hidden = *hidden};
        });
        ASSERT_NE(OverlayElement::front(f.window()), nullptr);
        hidden = true;
        f.app.update();
        EXPECT_EQ(OverlayElement::front(f.window()), nullptr);
        hidden = false;
        f.app.update();
        ASSERT_NE(OverlayElement::front(f.window()), nullptr);
        EXPECT_EQ(OverlayElement::front(f.window())->popup() == nullptr, dialog);
    }
}

TEST(TabView, AClickShowsThePageAndEachPageKeepsItsState) {
    State page{Page::One};
    State first{0};
    State second{0};
    Fixture f([=] {
        TabView(
           page,
           {
               {
                   Page::One,
                   "One",
                   "",
                   [=] {
                       State own{0};
                       Fill(Rectangle{}, {}) | OnClick{[=] {
                           own = *own + 1;
                           first = *own;
                       }};
                   },
               },
               {
                   Page::Two,
                   "Two",
                   "",
                   [=] {
                       Fill(Rectangle{}, {}) | OnClick{[=] {
                           second = *second + 1;
                       }};
                   },
               },
           })
           | plain;
    });
    f.click({100, 60});
    EXPECT_EQ(first.peek(), 1);
    f.click({150, 10}); // the second tab
    EXPECT_EQ(page.peek(), Page::Two);
    f.click({100, 60});
    EXPECT_EQ(first.peek(), 1);
    EXPECT_EQ(second.peek(), 1);
    f.click({50, 10});
    f.click({100, 60});
    EXPECT_EQ(first.peek(), 2); // the page kept its own State
}

} // namespace composi::ui

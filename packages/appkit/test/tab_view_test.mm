// KeptAlive, and the TabView that uses it.
#include "fixture.hpp"

#include "../src/hover.hpp"
#include "../src/menu.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/reactive/effect.hpp"
#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <vector>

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
                    Fill(Rectangle{}, {}) | Frame{40, 20};
                });
            }
        });
        configuration.pages();
    });
}};

void rows(int count) {
    Scroll([=] {
        LazyColumn(
           static_cast<std::size_t>(count),
           [](std::size_t i) {
               return i;
           },
           [](std::size_t) {
               Fill(Rectangle{}, {}) | Frame{.height = 30};
           });
    });
}

NSScrollView *scroll(Fixture &f) {
    return find<NSScrollView>(f.root());
}

} // namespace

TEST(KeptAlive, AHiddenElementLeavesTheWindowAndKeepsItsText) {
    State hidden{false};
    State text{""};
    Fixture f([=] {
        Box([=] {
            TextField(text);
        }) | KeptAlive{.hidden = *hidden}
           | kWindow;
    });
    NSTextField *field = find<NSTextField>(f.root());
    ASSERT_NE(field, nil);
    [f.window() makeFirstResponder:field];

    hidden = true;
    f.app.update();
    EXPECT_EQ(find<NSTextField>(f.root()), nil);
    EXPECT_EQ(field.window, nil);
    EXPECT_EQ(f.window().firstResponder, f.window());

    text = "new"; // the content still runs
    f.app.update();
    hidden = false;
    f.app.update();
    EXPECT_EQ(find<NSTextField>(f.root()), field);
    EXPECT_STREQ(field.stringValue.UTF8String, "new");
}

TEST(KeptAlive, AHiddenElementTakesNoSpaceAndCanStartHidden) {
    State hidden{true};
    Fixture f([=] {
        Column([=] {
            Button("a", [] {})
               | Frame{40, 30}
               | KeptAlive{.hidden = *hidden};
            Button("b", [] {}) | Frame{40, 30};
        }) | kWindow;
    });
    EXPECT_EQ(button(f.root(), 1), nil);
    double const top = [f.root() convertRect:button(f.root()).bounds fromView:button(f.root())].origin.y;
    hidden = false;
    f.app.update();
    NSView *second = button(f.root(), 1);
    ASSERT_NE(second, nil);
    EXPECT_EQ([f.root() convertRect:second.bounds fromView:second].origin.y, top + 30);
}

TEST(KeptAlive, AHiddenElementIsNotHoveredAndHasNoFocus) {
    State hidden{false};
    State hovered{false};
    State focused{true};
    State text{""};
    Fixture f([=] {
        Box([=] {
            TextField(text) | Focused{focused};
        }) | Frame{200, 100}
           | Hovered{hovered}
           | KeptAlive{.hidden = *hidden};
    });
    static_cast<ComposiPointerView *>(f.root()).pointer = NSMakePoint(100, 50);
    f.app.update();
    EXPECT_TRUE(hovered.peek());
    EXPECT_TRUE(focused.peek());
    hidden = true;
    f.app.update();
    f.app.update();
    EXPECT_FALSE(hovered.peek());
    EXPECT_FALSE(focused.peek());
}

TEST(KeptAlive, AShortcutAndVoiceOverDoNotFindAHiddenElement) {
    State hidden{false};
    State clicks{0};
    Fixture f([=] {
        Button("a", [=] {
            clicks = *clicks + 1;
        }) | Shortcut{"k"}
           | KeptAlive{.hidden = *hidden};
    });
    EXPECT_EQ([f.root() accessibilityChildren].count, 1U);
    hidden = true;
    f.app.update();
    EXPECT_FALSE(ShortcutElement::perform(key(@"k", NSEventModifierFlagCommand), f.window()));
    EXPECT_EQ([f.root() accessibilityChildren].count, 0U);
    hidden = false;
    f.app.update();
    EXPECT_TRUE(ShortcutElement::perform(key(@"k", NSEventModifierFlagCommand), f.window()));
    EXPECT_EQ(clicks.peek(), 1);
}

TEST(KeptAlive, AnOverlayHidesAndComesBack) {
    for (bool const dialog : {false, true}) {
        State hidden{false};
        State open{true};
        State text{"x"};
        Fixture f([=] {
            Chain base = Text("a");
            NodeBuilder const content = [=] {
                TextField(text) | Frame{50, 20};
            };
            (dialog ? std::move(base) | Sheet{
                          open,
                          content,
                      }
                    : std::move(base) | Popover{open, content})
               | KeptAlive{.hidden = *hidden};
        });
        ASSERT_NE(OverlayElement::front(f.window()), nullptr);
        NSTextField *field = find<NSTextField>(f.front_root());
        ASSERT_NE(field, nil);

        hidden = true;
        f.app.update();
        EXPECT_EQ(OverlayElement::front(f.window()), nullptr);
        EXPECT_EQ(f.front_window(), f.window());
        EXPECT_EQ(field.window, nil);
        EXPECT_EQ(find<NSTextField>(f.root()), nil);

        hidden = false;
        f.app.update();
        EXPECT_NE(OverlayElement::front(f.window()), nullptr);
        EXPECT_EQ(find<NSTextField>(f.front_root()), field);
        EXPECT_EQ(field.window, f.front_window());
        open = false;
        f.app.update();
        EXPECT_EQ(OverlayElement::front(f.window()), nullptr);
    }
}

TEST(KeptAlive, ALazyListCanChangeWhileItIsHidden) {
    State hidden{false};
    State exists{true};
    State count{100};
    Fixture f([=] {
        Box([=] {
            Scroll([=] {
                if (*exists) {
                    LazyColumn(
                       static_cast<std::size_t>(*count),
                       [](std::size_t i) {
                           return i;
                       },
                       [](std::size_t) {
                           Fill(Rectangle{}, {}) | Frame{.height = 30};
                       });
                }
            });
        }) | KeptAlive{.hidden = *hidden};
    });
    hidden = true;
    f.app.update();
    exists = false; // the scroll must not use the old stack
    f.app.update();
    exists = true;
    count = 10;
    f.app.update();
    hidden = false;
    f.app.update();
    EXPECT_EQ(scroll(f).documentView.frame.size.height, 300);
}

TEST(TabView, AClickShowsThePageAndEachPageKeepsItsState) {
    State page{Page::One};
    auto const starts = std::make_shared<std::vector<int>>();
    Fixture f([=] {
        TabView(
           page,
           {
               {
                   Page::One,
                   "One",
                   "",
                   [=] {
                       Effect([=] {
                           starts->push_back(1);
                       });
                       rows(100);
                   },
               },
               {
                   Page::Two,
                   "Two",
                   "",
                   [=] {
                       Effect([=] {
                           starts->push_back(2);
                       });
                       Text("b");
                   },
               },
           })
           | plain;
    });
    EXPECT_EQ(*starts, std::vector{1}); // the other page does not exist yet
    NSScrollView *list = scroll(f);
    ASSERT_NE(list, nil);
    EXPECT_TRUE(NSEqualSizes(list.frame.size, NSMakeSize(200, 80)));
    [list.contentView scrollToPoint:NSMakePoint(0, 1200)];
    f.app.update();

    click(f.root(), button(f.root(), 1));
    f.app.update();
    EXPECT_EQ(page.peek(), Page::Two);
    EXPECT_EQ(scroll(f), nil);
    EXPECT_EQ(*starts, (std::vector{1, 2}));

    click(f.root(), button(f.root(), 0));
    f.app.update();
    EXPECT_EQ(scroll(f), list);
    EXPECT_EQ(list.contentView.bounds.origin.y, 1200);
    EXPECT_EQ(*starts, (std::vector{1, 2}));
}

TEST(TabView, ARemovedPageStartsAgain) {
    State page{Page::Two};
    State has_two{true};
    auto const starts = std::make_shared<int>(0);
    Fixture f([=] {
        std::vector<TabPage<Page>> pages{
            {
                Page::One,
                "One",
                "",
                [] {
                    Text("a");
                },
            },
        };
        if (*has_two) {
            pages.push_back({
                Page::Two,
                "Two",
                "",
                [=] {
                    Effect([=] {
                        ++*starts;
                    });
                    Text("b");
                },
            });
        }
        TabView(page, pages) | plain;
    });
    EXPECT_EQ(*starts, 1);
    has_two = false; // no page has the value now
    f.app.update();
    page = Page::One;
    has_two = true;
    f.app.update();
    EXPECT_EQ(*starts, 1);
    page = Page::Two;
    f.app.update();
    EXPECT_EQ(*starts, 2);
}

TEST(TabView, EachOfOurStylesShowsTheTabsToVoiceOver) {
    for (TabViewStyle const &style : {TabViewStyle::Top, TabViewStyle::Segments, TabViewStyle::Sidebar}) {
        State page{Page::One};
        Fixture f([=] {
            TabView(
               page,
               {
                   {
                       Page::One,
                       "One",
                       "",
                       [] {
                           Text("a");
                       },
                   },
                   {
                       Page::Two,
                       "Two",
                       "",
                       [] {
                           Text("b");
                       },
                   },
               })
               | style;
        });
        NSArray *children = [f.root() accessibilityChildren];
        ASSERT_EQ(children.count, 3U); // two tabs, and the text of the page
        EXPECT_STREQ([children[1] accessibilityLabel].UTF8String, "Two");
        EXPECT_FALSE([children[1] isAccessibilitySelected]);
        EXPECT_TRUE([children[1] accessibilityPerformPress]);
        f.app.update();
        EXPECT_EQ(page.peek(), Page::Two);
        EXPECT_TRUE([[f.root() accessibilityChildren][1] isAccessibilitySelected]);
    }
}

} // namespace composi::ui

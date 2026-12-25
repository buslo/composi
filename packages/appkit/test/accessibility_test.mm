// What VoiceOver finds in a window.
#include "../src/presentation.hpp"
#include "fixture.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <string>

namespace composi::ui {
namespace {

std::string text(id value) {
    return value == nil ? "" : [value description].UTF8String;
}

/// The elements of the window without its title bar.
NSArray *elements(Fixture &f) {
    return f.front_window() == f.window() ? f.root().accessibilityChildren : @[ f.front_root() ];
}

/// One line for an element and for each one inside it: the role, the label, and the value.
void describe(NSArray *all,
              std::string &lines) {
    for (id element in all) {
        std::string const role = text([element accessibilityRole]).substr(2);
        lines += role + "|" + text([element accessibilityLabel]) + "|" + text([element accessibilityValue]) + "\n";
        if ([element isKindOfClass:NSView.class] && ![element isKindOfClass:NSControl.class]) {
            describe([element accessibilityChildren], lines);
        }
    }
}

std::string tree(Fixture &f) {
    std::string lines;
    describe(elements(f), lines);
    return lines;
}

id first(Fixture &f) {
    return elements(f).firstObject;
}

} // namespace

TEST(Accessibility, ATextAndANamedImageAreElements) {
    State name{"a"};
    Fixture f([=] {
        Column([=] {
            Text(*name) | Padding{3};
            Text("");
            Text("3") | Accessibility{.label = "3 unread"};
            Image("none.png");
            Image("none.png") | Accessibility{.label = "Photo"};
            Text("-") | Accessibility{.hidden = true};
        });
    });
    EXPECT_EQ(tree(f), "StaticText||a\nStaticText||3 unread\nImage|Photo|\n");
    id const element = first(f);
    name = "b";
    f.app.update();
    EXPECT_EQ(first(f), element);
    EXPECT_EQ(text([element accessibilityValue]), "b");
    EXPECT_EQ([element accessibilityParent], f.window());
}

TEST(Accessibility, AnElementThatIsGoneIsEmpty) {
    State shown{true};
    Fixture f([=] {
        if (*shown) {
            Text("a");
        }
    });
    id const element = first(f);
    shown = false;
    f.app.update();
    EXPECT_FALSE([element isAccessibilityElement]);
    EXPECT_EQ([element accessibilityValue], nil);
    EXPECT_EQ(elements(f).count, 0u);
}

TEST(Accessibility, ATextHasItsPlaceOnTheScreen) {
    Fixture f([] {
        Text("a")
           | Frame{20, 10}
           | Padding{30, 40, 0, 0}
           | Opacity{1}
           | kWindow;
    });
    NSRect const window = [f.window() convertRectToScreen:[f.root() convertRect:NSMakeRect(
                                                                                   30,
                                                                                   40,
                                                                                   20,
                                                                                   10)
                                                                         toView:nil]];
    NSRect const frame = [first(f) accessibilityFrame];
    EXPECT_TRUE(NSContainsRect(NSInsetRect(window, -2, -4), frame)) << NSStringFromRect(frame).UTF8String << NSStringFromRect(window).UTF8String;
    EXPECT_EQ([f.root() accessibilityHitTest:NSMakePoint(NSMidX(frame), NSMidY(frame))], first(f));
}

TEST(Accessibility, ALabelNamesTheControlInside) {
    State name{""};
    State on{false};
    int clicks = 0;
    Fixture f([=, &clicks] {
        Column([=, &clicks] {
            Button("x", [&clicks] {
                ++clicks;
            }) | Accessibility{
                .label = "Close",
                .hint = "Closes the tab",
            };
            Toggle(on) | Accessibility{.label = "Wi-Fi"};
            TextField(name) | Accessibility{.label = "Name"};
            Button(
               [] {
                   Image("none.png") | Accessibility{.label = "Add"};
               },
               [] {});
        });
    });
    EXPECT_EQ(tree(f), "Button|Close|\nCheckBox|Wi-Fi|0\nTextField|Name|\nButton|Add|\n");
    EXPECT_EQ(text([first(f) accessibilityHelp]), "Closes the tab");
    EXPECT_TRUE([first(f) accessibilityPerformPress]);
    EXPECT_EQ(clicks, 1);
}

TEST(Accessibility, AButtonInARowKeepsItsOwnName) {
    Fixture f([] {
        Row([] {
            Text("a");
            Button("Delete", [] {});
        }) | OnClick{[] {}}
           | Accessibility{.label = "Row"};
    });
    EXPECT_EQ(tree(f), "Button|Row|\nButton|Delete|\n");
}

TEST(Accessibility, ARoleMakesOneElementOutOfItsContent) {
    int steps = 0;
    Fixture f([&steps] {
        Row([] {
            Text("a");
            Button("b", [] {});
        }) | Accessibility{
            .role = Role::Slider,
            .label = "Volume",
            .value = "40 %",
            .on_step = [&steps](int by) {
                steps += by;
            },
        };
    });
    EXPECT_EQ(tree(f), "Slider|Volume|40 %\n");
    EXPECT_FALSE(button(f.root()).accessibilityElement);
    [first(f) accessibilityPerformIncrement];
    EXPECT_EQ(steps, 1);
    [first(f) accessibilityPerformDecrement];
    EXPECT_EQ(steps, 0);
}

TEST(Accessibility, AGroupKeepsItsElements) {
    Fixture f([] {
        Column([] {
            Text("a");
            Button("b", [] {});
        }) | Accessibility{
            .role = Role::Group,
            .label = "Members",
        };
    });
    EXPECT_EQ(tree(f), "Group|Members|\nStaticText||a\nButton|b|\n");
    EXPECT_EQ([[first(f) accessibilityChildren].firstObject accessibilityParent], first(f));
}

TEST(Accessibility, TheControlsHaveARoleAndAValue) {
    State on{false};
    State volume{0.5};
    State copies{2.0};
    State plan{1};
    Fixture f([=] {
        Column([=] {
            LabeledContent("Mic", [=] {
                Toggle(on);
            });
            LabeledContent("Volume", [=] {
                Slider(volume);
            });
            LabeledContent("Copies", [=] {
                Stepper(copies);
            });
            LabeledContent("Plan", [=] {
                Picker(
                   plan,
                   {
                       {0, "Free"},
                       {1, "Pro"},
                   });
            });
            LabeledContent("Tabs", [=] {
                Picker(
                   plan,
                   {
                       {0, "Free"},
                       {1, "Pro"},
                   })
                   | PickerStyle::Segments;
            });
            ProgressView(0.25);
            Spinner();
        });
    });
    EXPECT_EQ(tree(f), "StaticText||Mic\nCheckBox|Mic|0\n"
                       "StaticText||Volume\nSlider|Volume|50 %\n"
                       "StaticText||Copies\nIncrementor|Copies|2\n"
                       "StaticText||Plan\nPopUpButton|Plan|Pro\n"
                       "StaticText||Tabs\nGroup|Tabs|\nRadioButton|Free|0\nRadioButton|Pro|1\n"
                       "ProgressIndicator||25 %\nBusyIndicator||\n");
    [elements(f)[1] accessibilityPerformPress];
    [elements(f)[3] accessibilityPerformIncrement];
    [elements(f)[5] accessibilityPerformDecrement];
    EXPECT_TRUE(*on);
    EXPECT_DOUBLE_EQ(*volume, 0.55);
    EXPECT_EQ(*copies, 1);
    f.app.update();
    EXPECT_EQ(text([elements(f)[1] accessibilityValue]), "1");
}

TEST(Accessibility, ADisabledControlDoesNothing) {
    State on{false};
    State volume{0.5};
    Fixture f([=] {
        Column([=] {
            Toggle(on);
            Slider(volume);
        }) | Disabled{};
    });
    for (id element in elements(f)) {
        EXPECT_FALSE([element isAccessibilityEnabled]);
        [element accessibilityPerformPress];
        [element accessibilityPerformIncrement];
    }
    EXPECT_FALSE(*on);
    EXPECT_EQ(*volume, 0.5);
}

TEST(Accessibility, AScrollHasItsContentAndABarIsBeforeIt) {
    Fixture f([] {
        Scroll([] {
            Text("row");
        }) | SafeAreaInset{Edge::Top, [] {
                               Text("bar");
                           }}
           | SafeAreaInset{Edge::Bottom, [] {
                               Text("end");
                           }};
    });
    NSArray *all = elements(f);
    ASSERT_EQ(all.count, 3u);
    EXPECT_EQ(text([all[0] accessibilityValue]), "bar");
    EXPECT_EQ(text([all[1] accessibilityRole]), "AXScrollArea");
    EXPECT_EQ(text([all[2] accessibilityValue]), "end");
    id const row = [all[1] accessibilityChildren].firstObject;
    EXPECT_EQ(text([row accessibilityValue]), "row");
    EXPECT_EQ([row accessibilityParent], all[1]);
}

TEST(Accessibility, ADialogHidesTheWindowBehindIt) {
    State open{true};
    Fixture f([=] {
        Button("behind", [] {}) | Sheet{open, [] {
                                            Text("in front");
                                        }};
    });
    EXPECT_EQ(tree(f), "Sheet||\nStaticText||in front\n");
    EXPECT_TRUE([first(f) isAccessibilityModal]);
    EXPECT_TRUE([f.window().accessibilityChildren containsObject:first(f)]);
    open = false;
    f.app.update();
    EXPECT_EQ(tree(f), "Button|behind|\n");
}

TEST(Accessibility, AMenuHasItemsAndTheFocusFollowsTheHighlight) {
    Fixture f([] {
        Menu("More", [] {
            MenuItem(
               "Pinned",
               [] {},
               {
                   .shortcut = Shortcut{"p"},
                   .checked = true,
               });
            MenuItem(
               "Off",
               [] {},
               {.disabled = true});
            SubMenu("Sort", [] {
                MenuItem("Name", [] {});
            });
        }) | kWindow;
    });
    EXPECT_EQ(tree(f), "MenuButton|More|\n");
    [first(f) accessibilityPerformPress];
    f.app.update();
    EXPECT_EQ(tree(f), "Menu||\nMenuItem|Pinned|✓\nMenuItem|Off|\nMenuItem|Sort|\n");
    EXPECT_EQ(f.root().accessibilityChildren.count, 0u); // the window behind it
    NSArray *items = [first(f) accessibilityChildren];
    EXPECT_EQ(text([items[0] accessibilityHelp]), "⌘P");
    EXPECT_FALSE([items[1] isAccessibilityEnabled]);
    auto const focused = [&] {
        return [static_cast<NSView *>(f.front_window().firstResponder) accessibilityFocusedUIElement];
    };
    EXPECT_EQ(focused(), items[0]);
    unichar const down = NSDownArrowFunctionKey;
    [f.front_window().firstResponder keyDown:key([NSString stringWithCharacters:&down length:1])];
    f.app.update();
    EXPECT_EQ(focused(), items[2]);
}

TEST(Accessibility, TheKeyboardFocusIsOnTheControl) {
    State on{false};
    Fixture f([=] {
        Toggle("a", on) | kWindow;
    });
    id const toggle = elements(f)[1];
    EXPECT_FALSE([toggle isAccessibilityFocused]);
    [toggle setAccessibilityFocused:YES];
    EXPECT_EQ(f.window().firstResponder, button(f.root()));
    EXPECT_TRUE([toggle isAccessibilityFocused]);
    EXPECT_EQ(NSAccessibilityUnignoredAncestor(f.window().firstResponder), toggle);
}

} // namespace composi::ui

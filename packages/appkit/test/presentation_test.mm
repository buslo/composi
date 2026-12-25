// Popovers, sheets, and alerts: panels in front of the content of a window.
#include "../src/focus.hpp"
#include "../src/menu.hpp"
#include "../src/presentation.hpp"
#include "fixture.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <optional>
#include <string>

namespace composi::ui {
namespace {

constexpr Color kRed{1, 0, 0};
constexpr Frame kFill{
    .width = kInfinity,
    .height = kInfinity,
};

OverlayElement *front(Fixture &f) {
    return OverlayElement::front(f.window());
}

/// The frame of the panel from the top left corner of the window. It can be outside of the window.
Rect panel(Fixture &f) {
    NSRect const frame = [f.window() convertRectFromScreen:front(f)->panel_on_screen()];
    return {
        {NSMinX(frame), f.root().bounds.size.height - NSMaxY(frame)},
        {frame.size.width, frame.size.height},
    };
}

NSResponder *focused(Fixture &f) {
    return FocusElement::focused_view(f.front_window());
}

/// Runs the main queue, for the tasks that wait for a later turn.
void wait(double seconds) {
    [NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}

bool press(Fixture &f,
           NSString *text) {
    return ShortcutElement::perform(key(text), f.window());
}

} // namespace

TEST(Popover, GoesOverTheEdgeOfItsWindowButNotOfTheScreen) {
    State open{true};
    State size{Size{40, 20}};
    Fixture f([=] {
        Fill(Rectangle{}, kRed)
           | Frame{20, 10}
           | Popover{open, [=] {
                         Fill(Rectangle{}, kRed) | Frame{(*size).width, (*size).height};
                     }}
           | kWindow;
    });
    EXPECT_EQ(panel(f), (Rect{{-10, 16}, {40, 20}})); // in the center below its anchor
    size = Size{300, 200};
    f.app.update();
    EXPECT_EQ(panel(f), (Rect{{-140, 16}, {300, 200}}));
    EXPECT_TRUE(NSContainsRect(f.front_window().frame, front(f)->panel_on_screen()));

    NSRect const screen = f.window().screen.visibleFrame;
    [f.window() setFrameOrigin:screen.origin];
    f.app.update();
    EXPECT_EQ(NSMinX(front(f)->panel_on_screen()), NSMinX(screen) + 8);
    EXPECT_EQ(panel(f).origin.y, -6 - 200); // there is no space below
    size = Size{9000, 9000};
    f.app.update();
    EXPECT_EQ(NSMinX(front(f)->panel_on_screen()), NSMinX(screen) + 8);
    EXPECT_EQ(NSMaxY(front(f)->panel_on_screen()), NSMaxY(screen) - 8);

    open = false;
    f.app.update();
    EXPECT_EQ(front(f), nullptr);
    EXPECT_EQ(f.root().subviews.count, 1u);
}

TEST(Popover, WrapsATextThatIsWiderThanTheScreen) {
    State open{true};
    std::string text;
    for (int i = 0; i < 1000; ++i) {
        text += "word ";
    }
    Fixture f([=] {
        Text("a")
           | Popover{open, [=] {
                         Text(text);
                     }}
           | kWindow;
    });
    EXPECT_LE(panel(f).size.width, f.window().screen.visibleFrame.size.width - 16);
    EXPECT_GT(panel(f).size.height, 30);
}

TEST(Popover, HasTheKeysAndGivesThemBack) {
    State open{false};
    State ask{false};
    State text{""};
    State outside{false};
    State inside{false};
    Fixture f([=] {
        TextField(text)
           | Focused{outside}
           | Popover{open, [=] {
                         TextField(text)
                            | Focused{inside}
                            | Frame{100, 20};
                     }}
           | Sheet{ask, [] {
                       Text("b");
                   }};
    });
    NSTextField *behind = find<NSTextField>(f.root());
    [f.window() makeFirstResponder:behind];
    f.app.update();
    EXPECT_TRUE(*outside);
    EXPECT_TRUE(f.window().canBecomeKeyWindow);
    [f.window() orderFront:nil];
    open = true;
    f.app.update();
    NSWindow *popup = f.front_window();
    ASSERT_NE(popup, f.window());
    EXPECT_TRUE(popup.visible);
    EXPECT_EQ(popup.parentWindow, f.window());
    EXPECT_TRUE(popup.canBecomeKeyWindow);
    EXPECT_FALSE(popup.canBecomeMainWindow);
    EXPECT_FALSE(f.window().canBecomeKeyWindow);
    EXPECT_TRUE([static_cast<NSView *>(focused(f)) isDescendantOf:popup.contentView]);
    f.app.update();
    EXPECT_TRUE(*inside);
    EXPECT_FALSE(*outside);

    NSPoint const before = popup.frame.origin;
    NSPoint const origin = f.window().frame.origin;
    [f.window() setFrameOrigin:NSMakePoint(origin.x + 30, origin.y + 20)];
    f.app.update();
    EXPECT_TRUE(*open);
    EXPECT_TRUE(NSEqualPoints(popup.frame.origin, NSMakePoint(before.x + 30, before.y + 20)));

    ask = true; // the dialog is in the window, so the popover in front of it must go away
    f.app.update();
    EXPECT_FALSE(popup.visible);
    EXPECT_EQ(f.front_window(), f.window());
    ask = false;
    f.app.update();
    EXPECT_TRUE(popup.visible);
    EXPECT_EQ(f.front_window(), popup);

    open = false;
    f.app.update();
    wait(0.3); // the way out
    f.app.update();
    EXPECT_FALSE(popup.visible);
    EXPECT_EQ(f.window().childWindows.count, 0u);
    EXPECT_TRUE(f.window().canBecomeKeyWindow);
    EXPECT_EQ(focused(f), behind);
    EXPECT_TRUE(*outside);
}

TEST(Popover, AClickOutsideOrEscapeClosesIt) {
    State open{true};
    int clicks = 0;
    Fixture f([=, &clicks] {
        Column([=, &clicks] {
            Button("a", [&clicks] {
                ++clicks;
            }) | Popover{open, [&clicks] {
                             Button("in", [&clicks] {
                                 clicks += 10;
                             }) | Padding{10};
                         }};
            Spacer();
        });
    });
    NSRect const area = [f.front_window() convertRectFromScreen:front(f)->panel_on_screen()];
    NSPoint const corner = [f.front_root() convertPoint:NSMakePoint(
                                                           NSMinX(area) + 2,
                                                           NSMaxY(area) - 2)
                                               fromView:nil];
    click(f.front_root(), corner); // the empty part of the panel
    EXPECT_TRUE(*open);
    click(f.front_root(), button(f.front_root()));
    EXPECT_EQ(clicks, 10);
    click(f.root(), NSMakePoint(100, 10)); // the button behind it
    EXPECT_EQ(clicks, 10);
    EXPECT_FALSE(*open);
    f.app.update();
    click(f.root(), NSMakePoint(100, 10));
    EXPECT_EQ(clicks, 11);

    EXPECT_FALSE(OverlayElement::escape(f.window()));
    open = true;
    f.app.update();
    EXPECT_TRUE(OverlayElement::escape(f.window()));
    EXPECT_FALSE(*open);
}

TEST(Popover, TheLastOneThatOpensIsInFront) {
    State first{false};
    State second{true};
    Fixture f([=] {
        Column([=] {
            Text("a") | Popover{first, [] {
                                    Text("first");
                                }};
            Text("b") | Popover{second, [] {
                                    Text("second");
                                }};
        });
    });
    OverlayElement const *old = front(f);
    first = true;
    f.app.update();
    EXPECT_NE(front(f), old);
    EXPECT_EQ(f.root().subviews.lastObject, front(f)->cover());
    EXPECT_GT(front(f)->cover().layer.zPosition, old->cover().layer.zPosition);
}

TEST(Popover, OpensFromAnotherOne) {
    State open{true};
    State inner{true};
    Fixture f([=] {
        Text("a")
           | Popover{open, [=] {
                         Fill(Rectangle{}, kRed)
                            | Frame{20, 10}
                            | Popover{inner, [] {
                                          Fill(Rectangle{}, kRed) | Frame{30, 10};
                                      }};
                     }}
           | kWindow;
    });
    double const outer_bottom = f.app.windows().at(0) != nullptr ? panel(f).origin.y - 6 : 0;
    EXPECT_EQ(panel(f).size, (Size{30, 10}));
    EXPECT_TRUE(OverlayElement::escape(f.window()));
    f.app.update();
    EXPECT_EQ(panel(f).origin.y + 10, outer_bottom); // below the anchor in the outer one
    EXPECT_TRUE(*open);
}

TEST(Overlay, HasTheThemeOfItsElementButNotItsRow) {
    State open{true};
    State name{""};
    Fixture f([=] {
        LabeledContent("Row", [=] {
            Text("a") | Popover{open, [=] {
                                    TextField(name);
                                }};
        }) | Font{.size = 20}
           | Disabled{};
    });
    NSTextField *field = find<NSTextField>(front(f)->view());
    EXPECT_EQ(field.font.pointSize, 20);
    EXPECT_TRUE(field.enabled);
    EXPECT_NE(field.alignment, NSTextAlignmentRight);
}

TEST(Sheet, IsInTheCenterAndBlocksTheWindow) {
    State open{true};
    int clicks = 0;
    int closes = 0;
    Fixture f([=, &clicks, &closes] {
        Button(
           [] {
               Spacer();
           },
           [&clicks] {
               ++clicks;
           })
           | kFill
           | Shortcut{
               .key = kReturnKey,
               .command = false,
           }
           | Sheet{open, [=, &closes] {
                       Button(
                          [] {
                              Text("x") | Frame{76, 40};
                          },
                          [=, &closes] {
                              ++closes;
                              open = false;
                          })
                          | Shortcut{
                              .key = kEscapeKey,
                              .command = false,
                          };
                   }};
    });
    EXPECT_EQ(panel(f), (Rect{{50, 25}, {100, 50}}));
    click(f.root(), NSMakePoint(5, 5));
    EXPECT_FALSE(press(f, @"\r")); // the button behind it
    EXPECT_EQ(clicks, 0);
    EXPECT_TRUE(*open);
    EXPECT_FALSE(OverlayElement::escape(f.window()));
    EXPECT_TRUE(press(f, @"\x1b"));
    EXPECT_EQ(closes, 1);
    f.app.update();
    EXPECT_TRUE(press(f, @"\r"));
    EXPECT_EQ(clicks, 1);
}

TEST(Sheet, KeepsTheFocusAndGivesItBack) {
    State open{false};
    State text{""};
    State outside{false};
    State inside{false};
    Fixture f([=] {
        Column([=] {
            TextField(text) | Focused{outside};
            TextField(text);
        }) | Sheet{open, [=] {
                       Column([=] {
                           TextField(text) | Focused{inside};
                           TextField(text);
                       }) | Frame{100, 60};
                   }};
    });
    NSTextField *behind = find<NSTextField>(f.root());
    [f.window() makeFirstResponder:behind];
    EXPECT_TRUE(*outside);
    open = true;
    f.app.update();
    NSView *overlay = front(f)->view();
    NSTextField *first = find<NSTextField>(overlay);
    EXPECT_EQ(focused(f), first);
    EXPECT_TRUE(*inside);
    EXPECT_FALSE(*outside);

    EXPECT_FALSE([f.window() makeFirstResponder:behind]);
    [f.window() recalculateKeyViewLoop];
    [f.window() selectNextKeyView:nil];
    EXPECT_NE(focused(f), first);
    EXPECT_TRUE([static_cast<NSView *>(focused(f)) isDescendantOf:overlay]);
    [f.window() selectNextKeyView:nil];
    EXPECT_EQ(focused(f), first); // it goes around
    [f.window() selectPreviousKeyView:nil];
    EXPECT_NE(focused(f), first);
    EXPECT_TRUE([static_cast<NSView *>(focused(f)) isDescendantOf:overlay]);

    open = false;
    f.app.update();
    EXPECT_EQ(focused(f), behind);
    EXPECT_TRUE(*outside);
}

TEST(Alert, RunsTheActionOfItsButton) {
    State open{true};
    State deleted{0};
    State role{AlertRole::Normal};
    Fixture f([=] {
        Text("a") | Alert{
            .open = open,
            .title = "Delete?",
            .buttons = {
                {
                    "Delete",
                    [=] {
                        deleted = *deleted + 1;
                    },
                    *role,
                },
                {
                    "Cancel",
                    {},
                    AlertRole::Cancel,
                },
            },
        };
    });
    EXPECT_TRUE(press(f, @"\r"));
    EXPECT_EQ(*deleted, 1);
    EXPECT_FALSE(*open);

    role = AlertRole::Destructive;
    open = true;
    f.app.update();
    EXPECT_FALSE(press(f, @"\r")); // Return must not delete
    EXPECT_TRUE(press(f, @"\x1b"));
    EXPECT_EQ(*deleted, 1);
    EXPECT_FALSE(*open);
}

} // namespace composi::ui

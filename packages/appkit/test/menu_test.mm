// Menus, and the keys for the buttons.
#include "../src/menu.hpp"
#include "../src/presentation.hpp"
#include "fixture.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <stdexcept>
#include <string>

namespace composi::ui {
namespace {

/// Sends a key to the view with the focus, and runs an update.
void press_key(Fixture &f,
               unichar code) {
    [f.front_window().firstResponder keyDown:key([NSString stringWithCharacters:&code length:1])];
    f.app.update();
}

NSView *front(Fixture &f) {
    return OverlayElement::front(f.window()) != nullptr ? OverlayElement::front(f.window())->view() : nil;
}

std::string label(NSView *view) {
    return view.accessibilityLabel.UTF8String;
}

} // namespace

TEST(Menu, ShowsTheNewestStateAndRunsAnItem) {
    State pinned{false};
    Component const divider([] {
        MenuDivider();
    });
    Fixture f([=, &divider] {
        Menu("More", [=, &divider] {
            MenuItem(
               "Pinned",
               [=] {
                   pinned = !*pinned;
               },
               {
                   .shortcut = Shortcut{"p"},
                   .checked = *pinned,
               });
            divider();
            MenuItem(
               "Off",
               [=] {
                   pinned = false;
               },
               {.disabled = true});
        }) | kWindow;
    });
    NSView *more = button(f.root());
    EXPECT_EQ(label(more), "More");
    click(f.root(), more);
    f.app.update();
    EXPECT_EQ(label(button(front(f), 0)), "Pinned ⌘P");
    click(f.front_root(), button(front(f), 0));
    f.app.update();
    EXPECT_TRUE(*pinned);
    EXPECT_EQ(front(f), nil);
    click(f.root(), more);
    f.app.update();
    EXPECT_EQ(label(button(front(f), 0)), "✓ Pinned ⌘P");
    click(f.front_root(), button(front(f), 1)); // the disabled one
    f.app.update();
    EXPECT_TRUE(*pinned);
    EXPECT_NE(front(f), nil);
}

TEST(Menu, HasTheKeysOfAMenu) {
    State text{""};
    State<std::string> chosen{""};
    Fixture f([=] {
        Column([=] {
            TextField(text);
            Menu("More", [=] {
                MenuItem("a", [=] {
                    chosen = "a";
                });
                MenuItem(
                   "b",
                   {},
                   {.disabled = true});
                SubMenu("c", [=] {
                    MenuItem("d", [=] {
                        chosen = "d";
                    });
                    MenuItem("e", [=] {
                        chosen = "e";
                    });
                });
            });
        });
    });
    NSTextField *field = find<NSTextField>(f.root());
    [f.window() makeFirstResponder:field];
    click(f.root(), button(f.root()));
    f.app.update();
    NSView *first = front(f);
    press_key(f, NSDownArrowFunctionKey); // a
    press_key(f, NSDownArrowFunctionKey); // c, because b is disabled
    press_key(f, NSRightArrowFunctionKey);
    EXPECT_NE(front(f), first);
    press_key(f, NSLeftArrowFunctionKey);
    EXPECT_EQ(front(f), first);
    press_key(f, NSRightArrowFunctionKey);
    press_key(f, NSUpArrowFunctionKey); // e, from the end
    press_key(f, '\r');
    EXPECT_EQ(*chosen, "e");
    EXPECT_EQ(front(f), nil);            // both levels
    EXPECT_NE(field.currentEditor, nil); // the focus is back
}

TEST(Menu, AClickOutsideClosesAllLevels) {
    Fixture f([] {
        Menu("More", [] {
            SubMenu("a", [] {
                MenuItem("b", {});
            });
        }) | kWindow;
    });
    auto const open = [&] {
        click(f.root(), button(f.root()));
        f.app.update();
        NSView *first = front(f);
        click(first, button(first));
        f.app.update();
        EXPECT_NE(front(f), first);
        return first;
    };
    NSView *first = open();
    click(first, button(first)); // in the first level, so only the second one closes
    f.app.update();
    EXPECT_EQ(front(f), first);
    click(f.root(), NSMakePoint(195, 95));
    f.app.update();
    EXPECT_EQ(front(f), nil);
    open();
    click(f.root(), NSMakePoint(195, 95));
    f.app.update();
    EXPECT_EQ(front(f), nil);
}

TEST(Menu, ClosesWhenItsWindowMovesOrTheAppIsNotActive) {
    Fixture f([] {
        Menu("More", [] {
            MenuItem("a", {});
        }) | kWindow;
    });
    auto const closes = [&](NSNotificationName name, id object) {
        click(f.root(), button(f.root()));
        f.app.update();
        EXPECT_NE(front(f), nil);
        [NSNotificationCenter.defaultCenter postNotificationName:name object:object];
        f.app.update();
        return front(f) == nil;
    };
    EXPECT_TRUE(closes(NSWindowDidMoveNotification, f.window()));
    EXPECT_TRUE(closes(NSApplicationDidResignActiveNotification, NSApp));
}

TEST(Menu, AnItemCanOpenADialog) {
    State text{""};
    State ask{false};
    Fixture f([=] {
        Column([=] {
            TextField(text);
            Menu("More", [=] {
                MenuItem("a", [=] {
                    ask = true;
                });
            });
        }) | Alert{
            .open = ask,
            .title = "b",
        };
    });
    NSTextField *field = find<NSTextField>(f.root());
    [f.window() makeFirstResponder:field];
    click(f.root(), button(f.root()));
    f.app.update();
    click(f.front_root(), button(front(f)));
    f.app.update();
    EXPECT_NE(front(f), nil);
    ask = false;
    f.app.update();
    EXPECT_NE(field.currentEditor, nil);
}

TEST(ContextMenu, OpensAtThePointer) {
    int clicks = 0;
    int deleted = 0;
    Fixture f([&] {
        Button(
           [] {
               Spacer();
           },
           [&clicks] {
               ++clicks;
           })
           | ContextMenu{[&deleted] {
                 MenuItem("Delete", [&deleted] {
                     ++deleted;
                 });
             }};
    });
    NSPoint const at = [f.root() convertPoint:NSMakePoint(40, 30) toView:nil];
    NSView *target = button(f.root());
    [target rightMouseDown:mouse(NSEventTypeRightMouseDown, at)];
    f.app.update();
    ASSERT_NE(front(f), nil);
    NSRect const panel = [f.window() convertRectFromScreen:OverlayElement::front(f.window())->panel_on_screen()];
    EXPECT_EQ(NSMinX(panel), 40);
    EXPECT_EQ(100 - NSMaxY(panel), 32); // from the top
    click(f.front_root(), button(front(f)));
    f.app.update();
    EXPECT_EQ(deleted, 1);
    EXPECT_EQ(front(f), nil);

    NSEvent *control = [NSEvent mouseEventWithType:NSEventTypeLeftMouseDown location:at modifierFlags:NSEventModifierFlagControl timestamp:0 windowNumber:0 context:nil eventNumber:0 clickCount:1 pressure:1];
    [target mouseDown:control];
    [target mouseUp:mouse(NSEventTypeLeftMouseUp, at)];
    f.app.update();
    EXPECT_NE(front(f), nil);
    EXPECT_EQ(clicks, 0);
}

TEST(MenuBar, AddsItsMenusAndListensToTheirKeys) {
    [NSApplication sharedApplication];
    NSApp.mainMenu = [[NSMenu alloc] init];
    [NSApp.mainMenu addItem:[[NSMenuItem alloc] init]];
    State two{false};
    int runs = 0;
    {
        App app([=, &runs] {
            MenuBar([=, &runs] {
                SubMenu("File", [&runs] {
                    MenuItem(
                       "New",
                       [&runs] {
                           ++runs;
                       },
                       {.shortcut = Shortcut{"n"}});
                });
                if (*two) {
                    SubMenu("View", {});
                }
            });
            Window({}, [] {});
        });
        app.update();
        EXPECT_EQ(app.windows().size(), 1u);
        ASSERT_EQ(NSApp.mainMenu.numberOfItems, 2);
        EXPECT_STREQ(NSApp.mainMenu.itemArray[1].submenu.title.UTF8String, "File");
        MenuBarElement::refresh_all();
        EXPECT_TRUE([NSApp.mainMenu performKeyEquivalent:key(@"n", NSEventModifierFlagCommand)]);
        EXPECT_EQ(runs, 1);
        two = true;
        app.update();
        EXPECT_EQ(NSApp.mainMenu.numberOfItems, 3);
    }
    EXPECT_EQ(NSApp.mainMenu.numberOfItems, 1);
    NSApp.mainMenu = nil;
}

TEST(MenuBar, IsOnlyAtTheTop) {
    EXPECT_THROW(Fixture([] {
                     MenuBar([] {});
                 }),
                 std::logic_error);
    EXPECT_THROW(Fixture([] {
                     MenuItem("a", {});
                 }),
                 std::logic_error);
}

TEST(Shortcut, ClicksTheElement) {
    State off{false};
    State on{false};
    int saves = 0;
    Fixture f([=, &saves] {
        Column([=, &saves] {
            Button("Save", [&saves] {
                ++saves;
            }) | Shortcut{"s"}
               | Disabled{*off};
            Toggle("a", on) | Shortcut{
                .key = "t",
                .shift = true,
            };
        });
    });
    auto const press = [&](NSString *text, NSEventModifierFlags flags) {
        return ShortcutElement::perform(key(text, flags), f.window());
    };
    EXPECT_TRUE(press(@"s", NSEventModifierFlagCommand));
    EXPECT_EQ(saves, 1);
    EXPECT_FALSE(press(@"s", 0));
    EXPECT_FALSE(press(@"S", NSEventModifierFlagCommand | NSEventModifierFlagShift));
    EXPECT_TRUE(press(@"T", NSEventModifierFlagCommand | NSEventModifierFlagShift));
    EXPECT_TRUE(*on);
    EXPECT_FALSE(ShortcutElement::perform(key(@"s", NSEventModifierFlagCommand), nil));
    off = true;
    f.app.update();
    EXPECT_FALSE(press(@"s", NSEventModifierFlagCommand));
}

TEST(Shortcut, LeavesTheKeysOfAnInput) {
    State text{""};
    State one_line{true};
    int clicks = 0;
    Fixture f([=, &clicks] {
        Column([=, &clicks] {
            if (*one_line) {
                TextField(text);
            } else {
                TextEditor(text);
            }
            Button("a", [&clicks] {
                ++clicks;
            }) | Shortcut{
                .key = kReturnKey,
                .command = false,
            };
            Button("b", [&clicks] {
                ++clicks;
            }) | Shortcut{
                .key = "j",
                .command = false,
            };
        });
    });
    auto const press = [&](NSString *code) {
        return ShortcutElement::perform(key(code), f.window());
    };
    [f.window() makeFirstResponder:nil];
    EXPECT_TRUE(press(@"j"));
    [f.window() makeFirstResponder:find<NSTextField>(f.root())];
    EXPECT_FALSE(press(@"j"));
    EXPECT_TRUE(press(@"\r"));
    one_line = false;
    f.app.update();
    [f.window() makeFirstResponder:find<NSTextView>(f.root())];
    EXPECT_FALSE(press(@"\r"));
    EXPECT_EQ(clicks, 2);
}

} // namespace composi::ui

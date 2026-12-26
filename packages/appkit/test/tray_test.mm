// The icon in the menu bar, its menu, and the panel below it.
#include "../src/tray.hpp"
#include "fixture.hpp"

#include "composi/ui/platform/system_tray.hpp"
#include "composi/ui/widgets.hpp"

#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>

namespace composi::ui {
namespace {

using layout::Point;
using layout::Rect;

constexpr char const *kIcon = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"24\" height=\"24\"><rect width=\"24\" height=\"24\" fill=\"currentColor\"/></svg>";

WindowElement *panel(App &app) {
    for (WindowElement *window : app.windows()) {
        if (window->is_panel()) {
            return window;
        }
    }
    return nullptr;
}

} // namespace

TEST(SystemTray, OpensAPanelWithTheSizeOfItsContent) {
    [NSApplication sharedApplication];
    State<bool> open{false};
    State<double> width{120};
    App app([=] {
        SystemTray({.open = open}, [=] {
            Fill(Rectangle{}, {}) | Frame{*width, 80};
        });
    });
    app.update();
    EXPECT_EQ(panel(app), nullptr);
    open = true;
    app.update();
    ASSERT_NE(panel(app), nullptr);
    NSWindow *window = panel(app)->window();
    EXPECT_EQ(window.frame.size.width, 120);
    EXPECT_EQ(window.frame.size.height, 80);
    EXPECT_FALSE(window.canBecomeMainWindow);
    width = 200;
    app.update();
    EXPECT_EQ(window.frame.size.width, 200);
}

TEST(SystemTray, ClosesWithEscapeAndCmdWAndAClickOutside) {
    [NSApplication sharedApplication];
    State<bool> open{true};
    App app([=] {
        SystemTray({.open = open}, [] {
            Text("a");
        });
    });
    app.update();
    EXPECT_FALSE(app.escape_panel(nil));
    EXPECT_TRUE(app.escape_panel(panel(app)->window()));
    app.update();
    EXPECT_FALSE(*open);
    EXPECT_EQ(panel(app), nullptr);

    open = true;
    app.update();
    [panel(app)->window() performClose:nil];
    app.update();
    EXPECT_FALSE(*open);

    open = true;
    app.update();
    panel(app)->clicked_outside();
    app.update();
    EXPECT_FALSE(*open);
}

TEST(SystemTray, TheIconHasTheOptions) {
    [NSApplication sharedApplication];
    int clicks = 0;
    TrayIconElement icon(std::make_shared<TrayAnchor>());
    icon.set(
       {
           .icon = kIcon,
           .title = "3",
           .tooltip = "Mail",
       },
       [&](bool) {
           ++clicks;
       },
       false);
    NSStatusBarButton *button = icon.item().button;
    EXPECT_TRUE([button.image isTemplate]);
    EXPECT_EQ(button.image.size.height, 18);
    EXPECT_STREQ(button.title.UTF8String, "3");
    EXPECT_STREQ(button.accessibilityLabel.UTF8String, "Mail");
    icon.clicked(false);
    icon.clicked(true);
    EXPECT_EQ(clicks, 2);
}

TEST(SystemTray, ARightClickOpensTheMenu) {
    [NSApplication sharedApplication];
    State<bool> open{true};
    State<int> chosen{0};
    App app([=] {
        SystemTray(
           {
               .open = open,
               .menu = [=] {
                   MenuItem("First", [=] {
                       chosen = 1;
                   });
                   MenuItem("Second", [=] {
                       chosen = 2;
                   });
               },
           },
           [] {
               Text("a");
           });
    });
    app.update();
    auto const *icon = app.tray_icons().at(0);
    ASSERT_NE(icon, nullptr);
    icon->clicked(true);
    app.update();
    EXPECT_FALSE(*open); // the menu replaces the content
    ASSERT_NE(panel(app), nullptr);
    NSView *root = panel(app)->window().contentView;
    click(root, button(root, 1));
    app.update();
    EXPECT_EQ(*chosen, 2);
    EXPECT_EQ(panel(app), nullptr);

    icon->clicked(true);
    app.update();
    icon->clicked(false); // closes the menu
    app.update();
    EXPECT_EQ(panel(app), nullptr);
    icon->clicked(false);
    app.update();
    EXPECT_TRUE(*open);
}

TEST(SystemTray, CannotBeInAWindow) {
    [NSApplication sharedApplication];
    EXPECT_THROW(
       App([] {
           Window({}, [] {
               SystemTray({});
           });
       }),
       std::logic_error);
}

TEST(SystemTray, ThePanelStaysOnTheScreen) {
    Rect const space{{0, 30}, {1000, 700}};
    // Below an icon in a menu bar, and at the right edge.
    EXPECT_EQ(tray_panel_place(
                 TrayPanelKind::Content,
                 {{500, 0}, {20, 30}},
                 {100, 200},
                 space),
              (Point{460, 31}));
    EXPECT_EQ(tray_panel_place(
                 TrayPanelKind::Content,
                 {{980, 0}, {20, 30}},
                 {100, 200},
                 space),
              (Point{892, 31}));
    // A menu starts at the left edge.
    EXPECT_EQ(
       tray_panel_place(
          TrayPanelKind::Menu,
          {{500, 0}, {20, 30}},
          {100, 200},
          space),
       (Point{500, 31}));
    // Above a taskbar at the bottom.
    EXPECT_EQ(tray_panel_place(
                 TrayPanelKind::Content,
                 {{500, 735}, {20, 20}},
                 {100, 200},
                 space),
              (Point{460, 529}));
}

} // namespace composi::ui

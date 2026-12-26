// The parts of the system outside of a window: the notifications, the global shortcuts, and the last place of a window.
#include "../src/global_shortcut.hpp"
#include "fixture.hpp"

#include "composi/ui/platform/notification.hpp"
#include "composi/ui/widgets.hpp"

#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <optional>
#include <stdexcept>
#include <string>

namespace composi::ui {

// The test program has no bundle, so the system gets nothing.

TEST(Notification, RunsTheFunctionOfTheClickOnce) {
    int clicks = 0;
    show_notification({
        .title = "Hello",
        .on_click = [&] {
            ++clicks;
        },
        .key = "a",
    });
    notification_clicked("a", std::nullopt);
    notification_clicked("a", std::nullopt);
    EXPECT_EQ(clicks, 1);
}

TEST(Notification, RunsTheFunctionOfAButton) {
    std::string clicked;
    show_notification({
        .title = "Hello",
        .on_click = [&] {
            clicked = "message";
        },
        .buttons = {
            {"One", [&] {
                 clicked = "one";
             }},
            {"Two", [&] {
                 clicked = "two";
             }},
        },
        .key = "b",
    });
    notification_clicked("b", 1);
    EXPECT_EQ(clicked, "two");
}

TEST(Notification, ReplacesTheOneWithTheSameKeyAndForgetsAClosedOne) {
    std::string clicked;
    for (char const *name : {"old", "new"}) {
        show_notification({
            .title = name,
            .on_click = [&clicked, name] {
                clicked = name;
            },
            .key = "c",
        });
    }
    notification_clicked("c", std::nullopt);
    EXPECT_EQ(clicked, "new");
    clicked = "";
    show_notification({
        .title = "Hello",
        .on_click = [&] {
            clicked = "closed";
        },
        .key = "c",
    });
    close_notification("c");
    notification_clicked("c", std::nullopt);
    EXPECT_EQ(clicked, "");
}

TEST(GlobalShortcut, FindsTheNumberOfAKey) {
    EXPECT_EQ(key_code(kSpaceKey), 49U);
    EXPECT_TRUE(key_code("m").has_value());
    EXPECT_FALSE(key_code("no such key").has_value());
}

TEST(GlobalShortcut, IsAtTheTopOnly) {
    [NSApplication sharedApplication];
    Shortcut const shortcut{
        .key = kEndKey,
        .shift = true,
        .option = true,
        .control = true,
    };
    State<bool> on{true};
    App app([=] {
        if (*on) {
            GlobalShortcut(shortcut, [] {});
        }
    });
    app.update();
    on = false; // gives the key back
    app.update();
    EXPECT_THROW(Fixture([=] {
                     GlobalShortcut(shortcut, [] {});
                 }),
                 std::logic_error);
}

TEST(WindowPlace, OpensAtTheLastPlace) {
    [NSApplication sharedApplication];
    State<std::string> place{""};
    NSRect moved{};
    NSPoint next = NSZeroPoint;
    auto const content = [=] {
        Window(
           {
               .width = 300,
               .height = 200,
               .place = place,
           },
           [] {});
    };
    {
        App app(content);
        app.update();
        WindowElement *element = app.windows().at(0);
        NSWindow *window = element->window();
        element->keep_place();
        EXPECT_EQ(place.peek(), ""); // before the first show, the place is not from the user
        element->show_once(next);
        EXPECT_EQ(place.peek(), ""); // and the first place is also not from the user
        moved = NSInsetRect(
           window.frame,
           20,
           10);
        [window setFrame:moved display:NO];
        EXPECT_NE(place.peek(), "");
    }
    App app(content);
    app.update();
    app.windows().at(0)->show_once(next);
    EXPECT_TRUE(NSEqualRects(app.windows().at(0)->window().frame, moved));
}

} // namespace composi::ui

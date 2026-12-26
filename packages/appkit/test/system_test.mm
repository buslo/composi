// The parts of the system outside of a window: the notifications.
#include "fixture.hpp"

#include "composi/ui/platform/notification.hpp"
#include "composi/ui/widgets.hpp"

#include <gtest/gtest.h>

#include <optional>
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

} // namespace composi::ui

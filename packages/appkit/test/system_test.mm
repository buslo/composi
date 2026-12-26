// The parts of the system outside of a window: the links, the notifications, the global shortcuts, and the last place of a window.
#include "../src/global_shortcut.hpp"
#include "fixture.hpp"

#include "composi/ui/platform/notification.hpp"
#include "composi/ui/platform/open.hpp"
#include "composi/ui/widgets.hpp"

#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace composi::ui {
namespace {

void next_turn() {
    [NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.02]];
}

} // namespace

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

TEST(Notification, OpensItsLink) {
    std::vector<std::string> seen;
    App app([&] {
        OnOpenLink([&](Url const &url) {
            seen.push_back(url.text());
        });
    });
    show_notification({
        .title = "Hello",
        .on_click = [&] {
            seen.push_back("click");
        },
        .link = "heron://mail/1",
        .key = "d",
    });
    notification_clicked(
       "d",
       std::nullopt,
       "heron://mail/1");
    notification_clicked( // from an earlier run of the app
       "e",
       0,
       "heron://mail/2");
    next_turn();
    EXPECT_EQ(seen, (std::vector<std::string>{"heron://mail/1", "heron://mail/2"}));
}

TEST(Url, HasParts) {
    Url const url("Heron://mail/7/a%20b%2Fc/?reply=yes&text=1%3D2&empty#top");
    EXPECT_EQ(url.scheme(), "heron");
    EXPECT_EQ(url.parts(), (std::vector<std::string>{
                               "mail",
                               "7",
                               "a b/c",
                           }));
    EXPECT_EQ(url.number(1), 7);
    EXPECT_EQ(url.number(0), std::nullopt);
    EXPECT_EQ(url.part(9), "");
    EXPECT_EQ(url.query("reply"), "yes");
    EXPECT_EQ(url.query("text"), "1=2");
    EXPECT_EQ(url.query("empty"), "");
    EXPECT_EQ(url.query("other"), std::nullopt);
}

TEST(Url, AcceptsEachText) {
    EXPECT_EQ(Url("").parts().size(), 0U);
    EXPECT_EQ(Url("mail").part(0), "mail");
    EXPECT_EQ(Url("a:%").part(0), "%");
    EXPECT_EQ(Url("a:%4").part(0), "%4");
    EXPECT_EQ(Url("a:%zz").part(0), "%zz");
    EXPECT_EQ(Url("a:99999999999").number(0), std::nullopt);
    EXPECT_EQ(Url("a:7x").number(0), std::nullopt);
}

TEST(OnOpenLink, GetsALinkThatCameBeforeIt) {
    State<int> which{0};
    std::vector<std::string> seen;
    open_link("heron://a");
    App app([&] {
        if (*which > 0) {
            OnOpenLink([&, number = *which](Url const &url) {
                seen.push_back(std::to_string(number) + url.part(0));
            });
        }
    });
    next_turn();
    EXPECT_TRUE(seen.empty());
    which = 1;
    app.update();
    next_turn();
    which = 2; // the newest function runs
    app.update();
    open_link("heron://b");
    next_turn();
    EXPECT_EQ(seen, (std::vector<std::string>{"1a", "2b"}));
}

TEST(OnOpenFiles, GetsAllFilesTogether) {
    std::vector<std::filesystem::path> seen;
    App app([&] {
        OnOpenFiles([&](std::vector<std::filesystem::path> const &files) {
            seen = files;
        });
    });
    open_files({"/a.txt", "/b.txt"});
    next_turn();
    EXPECT_EQ(seen, (std::vector<std::filesystem::path>{"/a.txt", "/b.txt"}));
}

TEST(OnReopen, ReplacesTheActionOfTheSystem) {
    int calls = 0;
    {
        App app([&] {
            OnReopen([&] {
                ++calls;
            });
        });
        EXPECT_TRUE(reopen());
        next_turn();
        EXPECT_EQ(calls, 1);
    }
    EXPECT_FALSE(reopen());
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

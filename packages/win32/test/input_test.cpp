// The pointer and the keyboard: OnClick, OnDrag, OnKey, Hovered, Focused, Shortcut, and Disabled.
#include "fixture.hpp"

#include "click.hpp"
#include "input.hpp"

#include "composi/reactive/state.hpp"

#include <optional>
#include <string>
#include <vector>

namespace composi::ui {

TEST(OnClick, TheInnerOneWinsAndTheRestGoesToTheOuterOne) {
    std::string log;
    Fixture f([&] {
        Fill(Rectangle{}, {1, 0, 0})
           | Frame{40, 40}
           | OnClick{[&] {
                 log += "in ";
             }}
           | kWindow
           | OnClick{[&] {
                 log += "out ";
             }};
    });
    f.click({10, 10});
    f.click({100, 50});
    EXPECT_EQ(log, "in out ");
}

TEST(OnClick, AReleaseOutsideIsNoClick) {
    int clicks = 0;
    Fixture f([&] {
        Fill(Rectangle{}, {1, 0, 0})
           | Frame{40, 40}
           | OnClick{[&] {
                 ++clicks;
             }}
           | kWindow;
    });
    f.press_drag_release({{10, 10}, {100, 50}});
    EXPECT_EQ(clicks, 0);
    f.press_drag_release({
        {10, 10},
        {100, 50},
        {20, 20},
    });
    EXPECT_EQ(clicks, 1);
}

TEST(OnClick, AFrontElementGetsTheClickAfterItAppears) {
    State<bool> front{false};
    std::string log;
    Fixture f([&] {
        Box([&] {
            Fill(Rectangle{}, {}) | OnClick{[&] {
                log += "a";
            }};
            if (*front) {
                Fill(Rectangle{}, {}) | OnClick{[&] {
                    log += "b";
                }};
            }
        });
    });
    f.click({50, 50});
    front = true;
    f.app.update();
    f.click({50, 50});
    EXPECT_EQ(log, "ab");
}

TEST(OnClick, TheActionCanRemoveTheElement) {
    State<bool> open{true};
    Fixture f([=] {
        if (*open) {
            Text("close")
               | OnClick{[=] {
                     open = false;
                 }}
               | kWindow;
        }
    });
    f.click({10, 8});
    EXPECT_TRUE(f.all<ClickElement>().empty());
}

TEST(Clip, CutsTheClicks) {
    int clicks = 0;
    Fixture f([&] {
        Fill(Rectangle{}, {})
           | OnClick{[&] {
                 ++clicks;
             }}
           | Frame{100, 100}
           | Clip{Circle{}}
           | kWindow;
    });
    f.click({3, 3});
    EXPECT_EQ(clicks, 0);
    f.click({50, 50});
    EXPECT_EQ(clicks, 1);
}

TEST(OnDrag, ReportsThePointsFromThePressToTheRelease) {
    std::vector<Drag> drags;
    Fixture f([&] {
        Fill(Rectangle{}, {})
           | Frame{50, 20}
           | OnDrag{[&](Drag const &drag) {
                 drags.push_back(drag);
             }}
           | Padding{10}
           | kWindow;
    });
    f.window().pointer_pressed({15, 15});
    f.window().pointer_moved(Point{190, 90});
    f.window().pointer_released({190, 90});
    ASSERT_EQ(drags.size(), 3U);
    EXPECT_EQ(drags[0].phase, DragPhase::Begin);
    EXPECT_NEAR(
       drags[0].at.x,
       5,
       0.5);
    EXPECT_NEAR(
       drags[1].at.x,
       180,
       0.5);
    EXPECT_NEAR(
       drags[1].start.x,
       5,
       0.5);
    EXPECT_NEAR(
       drags[1].size.width,
       50,
       0.5);
    EXPECT_EQ(drags[2].phase, DragPhase::End);
}

TEST(OnKey, TheNearestOneThatUsesTheKeyGetsIt) {
    std::string log;
    Fixture f([&] {
        Fill(Rectangle{}, {})
           | OnKey{[&](KeyPress const &press) {
                 log += "in:" + press.key + " ";
                 return press.key == "a";
             }}
           | OnKey{[&](KeyPress const &press) {
                 log += "out:" + press.key + " ";
                 return true;
             }};
    });
    f.click({50, 50});
    EXPECT_TRUE(f.key({.key = "a"}));
    EXPECT_TRUE(f.key({.key = "b"}));
    EXPECT_EQ(log, "in:a in:b out:b ");
}

TEST(OnKey, KnowsTheNamesOfTheKeys) {
    EXPECT_EQ(key_press(VK_RETURN).key, kReturnKey);
    EXPECT_EQ(key_press(VK_PRIOR).key, kPageUpKey);
    EXPECT_EQ(key_press('S').key, "s");
    EXPECT_EQ(key_press(VK_SHIFT).key, "");
}

TEST(Hovered, FollowsThePointer) {
    State<bool> hovered{false};
    Fixture f([=] {
        Fill(Rectangle{}, {})
           | Frame{40, 40}
           | Hovered{hovered}
           | kWindow;
    });
    f.move({10, 10});
    EXPECT_TRUE(hovered.peek());
    f.move({100, 10});
    EXPECT_FALSE(hovered.peek());
    f.move({10, 10});
    f.window().pointer_moved(std::nullopt);
    EXPECT_FALSE(hovered.peek());
}

TEST(Focused, AStateMovesTheFocusAndTheUserWritesIt) {
    State<std::optional<int>> focus{std::nullopt};
    State<std::string> text{""};
    Fixture f([=] {
        Column([=] {
            TextField(text) | Focused{focus, 1};
            TextField(text) | Focused{focus, 2};
        }) | kWindow;
    });
    EXPECT_EQ(f.window().focused(), nullptr);
    focus = 2;
    f.app.update();
    ASSERT_NE(f.window().focused(), nullptr);
    f.key({
        .key = kTabKey,
        .shift = true,
    });
    EXPECT_EQ(focus.peek(), 1);
    f.key({.key = kTabKey});
    EXPECT_EQ(focus.peek(), 2);
    focus = std::nullopt;
    f.app.update();
    EXPECT_EQ(f.window().focused(), nullptr);
}

TEST(Focus, TabReachesTheButtonsAndSpaceClicks) {
    std::string log;
    Fixture f([&] {
        Button("a", [&] {
            log += "a";
        });
        Button("b", [&] {
            log += "b";
        }) | Disabled{};
        Button("c", [&] {
            log += "c";
        });
    });
    f.key({.key = kTabKey});
    f.key({.key = kSpaceKey});
    f.key({.key = kTabKey});
    f.key({.key = kReturnKey});
    f.key({.key = kTabKey}); // it goes around
    f.key({.key = kSpaceKey});
    EXPECT_EQ(log, "aca");
}

TEST(Shortcut, ClicksTheElementAndLeavesTheKeysOfAnInput) {
    State<std::string> text{""};
    int saved = 0;
    int closed = 0;
    Fixture f([&] {
        TextField(text);
        Button("Save", [&] {
            ++saved;
        }) | Shortcut{"s"};
        Button("Close", [&] {
            ++closed;
        }) | Shortcut{
            .key = "x",
            .command = false,
        };
    });
    EXPECT_TRUE(f.key({
        .key = "s",
        .command = true,
    }));
    EXPECT_EQ(saved, 1);
    f.key({.key = "x"});
    EXPECT_EQ(closed, 1);
    f.window().move_focus(true);
    f.key({.key = "x"}, 'X');
    EXPECT_EQ(closed, 1);
    f.key({
        .key = "s",
        .command = true,
    });
    EXPECT_EQ(saved, 2);
}

TEST(Disabled, TurnsOffEverythingInside) {
    int clicks = 0;
    State<bool> on{false};
    Fixture f([&] {
        Column([&] {
            Button("a", [&] {
                ++clicks;
            });
            Toggle(on);
        }) | Disabled{};
    });
    for (ClickElement *click : f.all<ClickElement>()) {
        Rect const rect = click->rect_in_window();
        f.click({rect.origin.x + 4, rect.origin.y + 4});
        EXPECT_FALSE(click->accepts_focus());
    }
    EXPECT_EQ(clicks, 0);
    EXPECT_FALSE(on.peek());
}

} // namespace composi::ui

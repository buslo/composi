// The pointer as a State. The tests send the events of the tracking area to the window.
#include "fixture.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <optional>
#include <string>

namespace composi::ui {
namespace {

/// Moves the pointer to a point from the top left corner.
void move(Fixture &f,
          NSPoint point) {
    [f.root() mouseMoved:mouse(NSEventTypeMouseMoved, [f.root() convertPoint:point toView:nil])];
}
void leave(Fixture &f) {
    [f.root() mouseExited:mouse(NSEventTypeMouseMoved, NSZeroPoint)];
}

/// Rows of 30 points. The State holds the index of the row below the pointer.
NodeBuilder rows(State<std::optional<int>> row) {
    return [=] {
        Scroll([=] {
            for (int i = 0; i < 10; ++i) {
                Fill(Rectangle{}, {})
                   | Frame{.height = 30}
                   | Hovered{row, i};
            }
        });
    };
}

} // namespace

TEST(Hover, FollowsThePointer) {
    State hovered{false};
    Fixture f([=] {
        Fill(Rectangle{}, {})
           | Frame{50, 50}
           | Hovered{hovered};
    }); // at 75, 25
    move(f, {100, 50});
    EXPECT_TRUE(*hovered);
    move(f, {10, 50});
    EXPECT_FALSE(*hovered);
    move(f, {100, 50});
    leave(f);
    EXPECT_FALSE(*hovered);
}

TEST(Hover, OneStateForManyRows) {
    State<std::optional<int>> row{std::nullopt};
    Fixture f(rows(row));
    move(f, {100, 40});
    EXPECT_EQ(*row, 1);
    f.app.update();
    move(f, {100, 10}); // to an earlier row, so the new one reports before the old one
    EXPECT_EQ(*row, 0);
    f.app.update();
    leave(f);
    EXPECT_EQ(*row, std::nullopt);
}

TEST(Hover, ABarHidesTheRowsBehindIt) {
    State<std::optional<int>> row{std::nullopt};
    State around{false};
    State in_bar{false};
    Fixture f([=] {
        Scroll([=] {
            for (int i = 0; i < 10; ++i) {
                Fill(Rectangle{}, {})
                   | Frame{.height = 30}
                   | Hovered{row, i};
            }
        }) | SafeAreaInset{Edge::Bottom, [=] {
                               Text("bar")
                                  | Frame{.height = 30}
                                  | Hovered{in_bar};
                           }}
           | Hovered{around};
    });
    move(f, {100, 50});
    EXPECT_EQ(*row, 1);
    f.app.update();
    move(f, {100, 80});
    EXPECT_EQ(*row, std::nullopt);
    EXPECT_TRUE(*in_bar);
    EXPECT_TRUE(*around);
}

TEST(Hover, AScrollMovesTheRowsBelowThePointer) {
    State<std::optional<int>> row{std::nullopt};
    Fixture f(rows(row));
    move(f, {100, 10});
    f.app.update();
    [static_cast<NSScrollView *>(f.root().subviews[0]).contentView scrollToPoint:NSMakePoint(
                                                                                    0,
                                                                                    90)];
    EXPECT_EQ(*row, 3);
}

TEST(Hover, AnUpdateCanMoveTheElementBelowThePointer) {
    State hovered{false};
    State wide{false};
    Fixture f([=] {
        Fill(Rectangle{}, {})
           | Frame{*wide ? 200.0 : 20.0, 100}
           | Hovered{hovered};
    });
    move(f, {10, 50});
    EXPECT_FALSE(*hovered);
    wide = true;
    f.app.update();
    EXPECT_TRUE(*hovered);
}

TEST(Hover, AHiddenPartIsNotBelowThePointer) {
    State hovered{false};
    Fixture f([=] {
        Fill(Rectangle{}, {})
           | Hovered{hovered}
           | Frame{150, 100}
           | Frame{50, 100}
           | Clip{Rectangle{}}; // visible from 75 to 125
    });
    move(f, {50, 50});
    EXPECT_FALSE(*hovered);
    move(f, {100, 50});
    EXPECT_TRUE(*hovered);
}

TEST(OnHover, RunsOnceAfterThePointerRests) {
    int calls = 0;
    State<int> number{1};
    int last = 0;
    Fixture f([&calls, &last, number] {
        Text(std::to_string(*number))
           | Frame{50, 50}
           | OnHover{[&calls, &last, value = *number] {
                         ++calls;
                         last = value;
                     },
                     {.delay = 0.05}};
    });
    auto const wait = [&](double seconds) {
        f.app.update();
        [NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
    };
    move(f, {100, 50});
    f.app.update();
    move(f, {10, 50}); // too early
    wait(0.15);
    EXPECT_EQ(calls, 0);
    move(f, {100, 50});
    f.app.update();
    number = 2; // the newest function runs
    wait(0.15);
    EXPECT_EQ(calls, 1);
    EXPECT_EQ(last, 2);
}

TEST(Hover, AClickGoesThrough) {
    std::string log;
    State hovered{false};
    Fixture f([&log, hovered] {
        Row([&log, hovered] {
            Text("a")
               | Frame{100, 100}
               | OnClick{[&log] {
                     log += "inner ";
                 }}
               | Hovered{hovered};
            Text("b")
               | Frame{100, 100}
               | Hovered{hovered};
        }) | OnClick{[&log] {
            log += "outer ";
        }};
    });
    click(f.root(), {50, 50});
    click(f.root(), {150, 50});
    EXPECT_EQ(log, "inner outer ");
}

} // namespace composi::ui

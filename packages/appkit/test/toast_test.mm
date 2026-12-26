// The toasts of a window, with their times and buttons.
#include "fixture.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace composi::ui {
namespace {

NodeBuilder screen(Toasts toasts) {
    return [=] {
        Fill(Rectangle{}, {})
           | ShowToasts{toasts};
    };
}

/// Runs the main queue, for the timers.
void wait(double seconds) {
    [NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}

std::vector<std::string> texts(Toasts const &toasts) {
    std::vector<std::string> found;
    for (auto const &item : toasts.items()) {
        found.push_back(item->toast.text);
    }
    return found;
}

using Texts = std::vector<std::string>;

} // namespace

TEST(Toast, ClosesAfterItsTime) {
    Toasts const toasts;
    Fixture f(screen(toasts));
    EXPECT_EQ(button(f.root()), nil);
    toasts.show({
        .text = "Saved",
        .seconds = 0.1,
    });
    f.app.update();
    EXPECT_NE(button(f.root()), nil); // the close button
    wait(0.5);
    EXPECT_TRUE(toasts.items().empty());
    EXPECT_EQ(button(f.root()), nil);
}

TEST(Toast, StaysWhileThePointerIsOnIt) {
    Toasts const toasts;
    Fixture f(screen(toasts));
    toasts.show({
        .text = "Saved",
        .seconds = 0.1,
    });
    f.app.update();
    NSView *close = button(f.root());
    NSPoint const center = [close convertPoint:NSMakePoint(
                                                  NSMidX(close.bounds),
                                                  NSMidY(close.bounds))
                                        toView:nil];
    [f.root() mouseMoved:mouse(NSEventTypeMouseMoved, center)];
    wait(0.4);
    EXPECT_EQ(texts(toasts), Texts{"Saved"});
    [f.root() mouseExited:mouse(NSEventTypeMouseMoved, NSZeroPoint)];
    wait(0.4);
    EXPECT_TRUE(toasts.items().empty());
}

TEST(Toast, KeepsThreeAndClosesAnErrorWithAnActionLast) {
    Toasts const toasts;
    toasts.show({
        .text = "error",
        .action = {"Try again", [] {}},
        .role = ToastRole::Error,
    });
    toasts.show({.text = "a"});
    toasts.show({.text = "b"});
    toasts.show({.text = "c"});
    EXPECT_EQ(texts(toasts), (Texts{
                                 "error",
                                 "b",
                                 "c",
                             }));
}

TEST(Toast, ReplacesTheOneWithTheSameKeyAndStartsItsTimeAgain) {
    Toasts const toasts;
    Fixture f(screen(toasts));
    toasts.show({
        .text = "one",
        .seconds = 0.2,
        .key = "move",
    });
    toasts.show({.text = "other"});
    f.app.update();
    toasts.show({
        .text = "two",
        .key = "move",
    });
    EXPECT_EQ(texts(toasts), (Texts{"two", "other"}));
    wait(0.5);
    EXPECT_EQ(texts(toasts), (Texts{"two", "other"}));
}

TEST(Toast, TheActionRunsAndClosesIt) {
    Toasts const toasts;
    State undone{0};
    Fixture f(screen(toasts));
    toasts.show({
        .text = "Moved",
        .action = {"Undo", [=] {
                       undone = *undone + 1;
                   }},
    });
    f.app.update();
    click(f.root(), button(f.root(), 0));
    EXPECT_EQ(*undone, 1);
    EXPECT_TRUE(toasts.items().empty());
}

TEST(Toast, TheCloseButtonDoesNotRunTheAction) {
    Toasts const toasts;
    State undone{0};
    Fixture f(screen(toasts));
    toasts.show({
        .text = "Moved",
        .action = {"Undo", [=] {
                       undone = *undone + 1;
                   }},
    });
    f.app.update();
    click(f.root(), button(f.root(), 1));
    EXPECT_EQ(*undone, 0);
    EXPECT_TRUE(toasts.items().empty());
}

TEST(Toast, AClickNextToItGoesToTheContent) {
    Toasts const toasts;
    State clicks{0};
    Fixture f([=] {
        Fill(Rectangle{}, {})
           | OnClick{[=] {
                 clicks = *clicks + 1;
             }}
           | ShowToasts{toasts};
    });
    toasts.show({.text = "a"});
    f.app.update();
    click(f.root(), NSMakePoint(5, 95));
    click(f.root(), NSMakePoint(100, 95)); // below the toast
    EXPECT_EQ(*clicks, 2);
}

TEST(Toast, AStyleDrawsIt) {
    Toasts const toasts;
    ToastStyle const plain{[](ToastStyleConfiguration const &configuration) {
        Fill(Rectangle{}, configuration.role == ToastRole::Error ? Color{1, 0, 0} : Color{0, 0, 1})
           | Frame{40, 20};
    }};
    Fixture f([=] {
        Fill(Rectangle{}, {})
           | ShowToasts{toasts}
           | plain;
    });
    toasts.show({
        .text = "a",
        .role = ToastRole::Error,
    });
    f.app.update();
    wait(0.4); // the end of the Transition
    EXPECT_EQ(Bitmap(f.root()).at(100, 74), (Pixel{255, 0, 0}));
}

} // namespace composi::ui

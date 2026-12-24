// Popovers, sheets, and alerts: panels in front of the content of a window.
#include "../src/focus.hpp"
#include "../src/menu.hpp"
#include "../src/presentation.hpp"
#include "fixture.hpp"

#include "compose/appkit/widgets.hpp"

#include "compose/reactive/state.hpp"

#include <gtest/gtest.h>

#include <optional>
#include <string>

namespace compose::appkit {
namespace {

constexpr Color kRed{1, 0, 0};
constexpr Frame kFill{.width = kInfinity, .height = kInfinity};

OverlayElement *front(Fixture &f) { return OverlayElement::front(f.window()); }

/// The frame of the panel in the window.
Rect panel(Fixture &f) { return front(f)->children()[0]->frame(); }

NSResponder *focused(Fixture &f) { return FocusElement::focused_view(f.window()); }

bool press(Fixture &f, NSString *text) { return ShortcutElement::perform(key(text), f.window()); }

} // namespace

TEST(Popover, StaysNextToItsElementAndInTheWindow) {
    State open{true};
    State y{0.0};
    State size{Size{40, 20}};
    Fixture f([=] {
        Fill(Rectangle{}, kRed) | Frame{20, 10} | Popover{open, [=] { Fill(Rectangle{}, kRed) | Frame{(*size).width, (*size).height}; }} | Padding{0, *y, 0, 0} | kWindow;
    });
    EXPECT_EQ(panel(f), (Rect{{8, 16}, {40, 20}})); // the left edge of the window moves it
    y = 80;
    f.app.update();
    EXPECT_EQ(panel(f).origin.y, 80 - 6 - 20); // there is no space below
    y = 0;
    size = Size{500, 500};
    f.app.update();
    EXPECT_EQ(panel(f).origin.x, 8);
    open = false;
    f.app.update();
    EXPECT_EQ(front(f), nullptr);
    EXPECT_EQ(f.root().subviews.count, 1u);
}

TEST(Popover, WrapsATextThatIsWiderThanTheWindow) {
    State open{true};
    Fixture f([=] { Text("a") | Popover{open, [] { Text("a long text that cannot fit on one line of a small window"); }} | kWindow; });
    EXPECT_LE(panel(f).size.width, 200 - 16);
    EXPECT_GT(panel(f).size.height, 30);
}

TEST(Popover, AClickOutsideOrEscapeClosesIt) {
    State open{true};
    int clicks = 0;
    Fixture f([=, &clicks] {
        Column([=, &clicks] {
            Button("a", [&clicks] { ++clicks; }) | Popover{open, [&clicks] { Button("in", [&clicks] { clicks += 10; }) | Padding{10}; }};
            Spacer();
        });
    });
    Rect const area = panel(f);
    click(f.root(), NSMakePoint(area.origin.x + 2, area.origin.y + 2)); // the empty part of the panel
    EXPECT_TRUE(*open);
    click(f.root(), NSMakePoint(area.origin.x + area.size.width / 2, area.origin.y + area.size.height / 2));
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
            Text("a") | Popover{first, [] { Text("first"); }};
            Text("b") | Popover{second, [] { Text("second"); }};
        });
    });
    OverlayElement const *old = front(f);
    first = true;
    f.app.update();
    EXPECT_NE(front(f), old);
    EXPECT_EQ(f.root().subviews.lastObject, front(f)->view());
    EXPECT_GT(front(f)->view().layer.zPosition, old->view().layer.zPosition);
}

TEST(Popover, OpensFromAnotherOne) {
    State open{true};
    State inner{true};
    Fixture f([=] {
        Text("a") | Popover{open, [=] { Fill(Rectangle{}, kRed) | Frame{20, 10} | Popover{inner, [] { Fill(Rectangle{}, kRed) | Frame{30, 10}; }}; }} | kWindow;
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
        LabeledContent("Row", [=] { Text("a") | Popover{open, [=] { TextField(name); }}; }) | Font{.size = 20} | Disabled{};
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
        Button([] { Spacer(); }, [&clicks] { ++clicks; }) | kFill | Shortcut{.key = kReturnKey, .command = false} |
            Sheet{open, [=, &closes] {
                      Button([] { Text("x") | Frame{76, 40}; }, [=, &closes] {
                          ++closes;
                          open = false;
                      }) | Shortcut{.key = kEscapeKey, .command = false};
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
        Text("a") | Alert{.open = open, .title = "Delete?", .buttons = {{"Delete", [=] { deleted = *deleted + 1; }, *role}, {"Cancel", {}, AlertRole::Cancel}}};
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

} // namespace compose::appkit

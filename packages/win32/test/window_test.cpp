// The windows, their frames, and the order of their elements.
#include "fixture.hpp"

#include "drag_box.hpp"
#include "fill.hpp"
#include "text.hpp"

#include "composi/reactive/state.hpp"
#include "composi/ui/platform/component.hpp"

#include <optional>
#include <stdexcept>
#include <string>

namespace composi::ui {
namespace {

LRESULT hit_test(WindowElement const &window,
                 Point at) {
    Point const screen = window.to_screen(at);
    return SendMessageW(
       window.handle(),
       WM_NCHITTEST,
       0,
       MAKELPARAM(static_cast<int>(screen.x), static_cast<int>(screen.y)));
}

} // namespace

TEST(Window, HasTheSizeOfItsOptions) {
    Fixture f([] {
        Text("a");
    });
    EXPECT_NEAR(
       f.window().size().width,
       200,
       1);
    EXPECT_NEAR(
       f.window().size().height,
       100,
       1);
}

TEST(Window, TheLimitsApplyToTheContent) {
    State<double> width{200};
    App app([=] {
        Window(
           {
               .width = *width,
               .height = 100,
               .min_width = 150,
               .max_width = 300,
           },
           [] {});
    });
    app.update();
    for (auto const &[wanted, expected] : {std::pair{500.0, 300.0}, std::pair{50.0, 150.0}}) {
        width = wanted;
        app.update();
        EXPECT_NEAR(
           app.windows()[0]->size().width,
           expected,
           1);
    }
}

TEST(Window, TheStateDecidesWhichWindowsAreOpen) {
    State<bool> second{false};
    App app([=] {
        Window({.title = "one"}, [] {
            Text("1");
        });
        if (*second) {
            Window(
               {
                   .title = "two",
                   .on_close = [=] {
                       second = false;
                   },
               },
               [] {
                   Text("2");
               });
        }
    });
    app.update();
    EXPECT_EQ(app.windows().size(), 1U);
    second = true;
    app.update();
    ASSERT_EQ(app.windows().size(), 2U);
    SendMessageW(
       app.windows()[1]->handle(),
       WM_CLOSE,
       0,
       0);
    app.update();
    EXPECT_EQ(app.windows().size(), 1U);
}

TEST(Window, AMisplacedWindowGivesAnError) {
    EXPECT_THROW(App([] {
                     Window({}, [] {
                         Window({}, [] {});
                     });
                 }),
                 std::logic_error);
    EXPECT_THROW(App([] {
                     Text("no window");
                 }),
                 std::logic_error);
}

TEST(Window, AFrameIsOnWholePixels) {
    Fixture f([] {
        Fill(Rectangle{}, {1, 0, 0})
           | Frame{33.3, 21.7}
           | kWindow;
    });
    auto const *fill = f.all<FillElement>().at(0);
    double const scale = f.window().scale();
    EXPECT_NEAR(
       fill->rect().size.width * scale,
       std::round(33.3 * scale),
       1e-6);
    EXPECT_NEAR(
       fill->rect().size.height * scale,
       std::round(21.7 * scale),
       1e-6);
}

TEST(Window, WithoutATitleBarTheContentStartsAtTheTop) {
    Fixture f(
       [] {
           Fill(Rectangle{}, {1, 0, 0});
       },
       {
           .width = 400,
           .height = 300,
           .title_bar = false,
       });
    EXPECT_NEAR(
       f.window().size().height,
       300,
       1);
    RECT frame{};
    GetWindowRect(f.window().handle(), &frame);
    EXPECT_EQ(static_cast<LONG>(f.window().to_screen({0, 0}).y), frame.top);
    EXPECT_EQ(hit_test(f.window(), {100, 1}), HTTOP);
    EXPECT_EQ(hit_test(f.window(), {100, 16}), HTCAPTION);
    EXPECT_EQ(hit_test(f.window(), {100, 100}), HTCLIENT);
    EXPECT_EQ(hit_test(f.window(), {395, 16}), HTCLOSE);
    EXPECT_EQ(hit_test(f.window(), {345, 16}), HTMAXBUTTON);
    EXPECT_EQ(hit_test(f.window(), {300, 16}), HTMINBUTTON);
}

TEST(Window, GivesItsMetricsToItsContent) {
    State<bool> bar{true};
    WindowButtons found;
    App app([&] {
        Window(
           {
               .width = 400,
               .height = 300,
               .title_bar = *bar,
           },
           [&] {
               component([&] {
                   found = window_metrics.current().buttons;
               });
           });
    });
    app.update();
    EXPECT_FALSE(found.visible);
    EXPECT_EQ(found.width_at(Align::End), 0);
    bar = false;
    app.update();
    EXPECT_TRUE(found.visible);
    EXPECT_EQ(found.width_at(Align::End), 3 * 46);
    EXPECT_EQ(found.width_at(Align::Start), 0);
    EXPECT_EQ(found.height, 32);
}

TEST(Window, GivesTheSizeTiersToItsContent) {
    State<double> width{400.0};
    std::optional<SizeTier> found;
    App app([&] {
        Window(
           {
               .width = *width,
               .height = 300,
           },
           [&] {
               component([&] {
                   found = window_metrics.current().width_tier;
               });
           });
    });
    app.update();
    EXPECT_EQ(found, SizeTier::Compact);
    width = 700;
    app.update();
    EXPECT_EQ(found, SizeTier::Medium);
}

TEST(WindowDragBox, OnlyTheBoxMovesTheWindow) {
    int clicks = 0;
    Fixture f(
       [&] {
           Column([&] {
               Spacer() | Frame{.height = 60};
               WindowDragBox([&] {
                   Button("Add", [&] {
                       ++clicks;
                   });
               }) | Frame{.height = 40};
               Spacer();
           });
       },
       {
           .width = 400,
           .height = 300,
           .title_bar = false,
       });
    EXPECT_EQ(hit_test(f.window(), {100, 16}), HTCLIENT);
    EXPECT_EQ(hit_test(f.window(), {300, 80}), HTCAPTION);
    EXPECT_EQ(hit_test(f.window(), {200, 80}), HTCLIENT); // the button in the center
    f.click({200, 80});
    EXPECT_EQ(clicks, 1);
}

TEST(WindowDragBox, KeepsItsContentClearOfTheWindowButtons) {
    Fixture f(
       [] {
           Column([] {
               WindowDragBox([] {
                   Row([] {
                       Spacer();
                       Text("end");
                   });
               }) | Frame{.height = 40};
               WindowDragBox([] {
                   Row([] {
                       Spacer();
                       Text("below");
                   });
               }) | Frame{.height = 40};
               Spacer();
           });
       },
       {
           .width = 400,
           .height = 300,
           .title_bar = false,
       });
    auto const end = [&](std::size_t i) {
        Rect const rect = f.all<TextElement>().at(i)->rect_in_window();
        return rect.origin.x + rect.size.width;
    };
    EXPECT_NEAR(
       end(0),
       400 - 3 * 46,
       1);
    EXPECT_NEAR(
       end(1),
       400,
       1); // the buttons do not reach the second row
    // The buttons have their normal size, also in a higher row.
    EXPECT_EQ(hit_test(f.window(), {395, 30}), HTCLOSE);
    EXPECT_EQ(hit_test(f.window(), {395, 36}), HTCAPTION);
    EXPECT_EQ(hit_test(f.window(), {264, 20}), HTMINBUTTON);
    EXPECT_EQ(hit_test(f.window(), {200, 20}), HTCAPTION);
}

TEST(Text, WrapsAtTheOfferedWidth) {
    Fixture f([] {
        Column([] {
            Text("one two three four five six seven") | Frame{.width = 60};
            Text("one two three four five six seven")
               | MaxLines{1}
               | Frame{.width = 60};
            Text("one");
        });
    });
    auto const texts = f.all<TextElement>();
    EXPECT_GT(texts[0]->rect().size.height, 3 * texts[2]->rect().size.height);
    EXPECT_NEAR(
       texts[1]->rect().size.height,
       texts[2]->rect().size.height,
       1);
    EXPECT_LE(texts[1]->rect().size.width, 60.5);
}

TEST(Text, ANewTextGetsANewSize) {
    State<std::string> text{"a"};
    Fixture f([=] {
        Text(*text);
    });
    double const before = f.all<TextElement>()[0]->rect().size.width;
    text = "a much longer text";
    f.app.update();
    EXPECT_GT(f.all<TextElement>()[0]->rect().size.width, before * 5);
}

} // namespace composi::ui

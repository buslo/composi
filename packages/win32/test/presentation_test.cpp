// The overlays: Popover, Sheet, Alert, Menu, ContextMenu, Picker, DatePicker, and the MenuBar.
#include "fixture.hpp"

#include "accessibility.hpp"
#include "click.hpp"
#include "fill.hpp"
#include "menu.hpp"
#include "presentation.hpp"
#include "text.hpp"

#include "composi/reactive/state.hpp"

#include <chrono>
#include <optional>
#include <stdexcept>
#include <string>

namespace composi::ui {
namespace {

std::size_t open_overlays(Fixture &f) {
    return f.all<OverlayElement>().size();
}

/// The middle of the element that has this text.
Point place_of(Fixture &f,
               std::string const &text) {
    for (TextElement const *element : f.all<TextElement>()) {
        if (element->description() == text) {
            Rect const rect = element->rect_in_window();
            return {rect.origin.x + rect.size.width / 2, rect.origin.y + rect.size.height / 2};
        }
    }
    ADD_FAILURE() << "no text " << text;
    return {};
}

} // namespace

TEST(Popover, AClickOutsideOrEscapeClosesIt) {
    State<bool> open{true};
    Fixture f(
       [=] {
           Text("anchor")
              | Popover{open, [] {
                            Text("inside");
                        }}
              | kWindow;
       },
       {
           .width = 400,
           .height = 300,
       });
    EXPECT_EQ(open_overlays(f), 1U);
    f.click(place_of(f, "inside"));
    EXPECT_TRUE(open.peek());
    f.click({390, 290});
    EXPECT_FALSE(open.peek());
    EXPECT_EQ(open_overlays(f), 0U);
    open = true;
    f.app.update();
    f.key({.key = kEscapeKey});
    EXPECT_FALSE(open.peek());
}

TEST(Popover, GoesOverTheEdgeAndFollowsItsWindow) {
    State<bool> open{true};
    State<bool> ask{false};
    Fixture f(
       [=] {
           Text("anchor")
              | Popover{open, [] {
                            Text("inside") | Frame{300, 200};
                        }}
              | Sheet{ask, [] {
                          Text("question");
                      }}
              | kWindow;
       },
       {
           .width = 120,
           .height = 80,
       });
    HWND const popup = f.all<OverlayElement>().at(0)->popup()->handle();
    RECT before{};
    GetWindowRect(popup, &before);
    EXPECT_GT((before.right - before.left) / f.window().scale(), 300);

    // Away from the edges of the screen, the popover has the same place below its anchor.
    auto const distance = [&](LONG x, LONG y) {
        SetWindowPos(
           f.window().handle(),
           nullptr,
           x,
           y,
           0,
           0,
           SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        f.app.update(); // WM_MOVE does it only in a window that is on the screen
        RECT frame{};
        GetWindowRect(popup, &frame);
        return frame.top - y;
    };
    EXPECT_EQ(distance(500, 100), distance(520, 140));

    ask = true;
    f.app.update();
    EXPECT_EQ(open_overlays(f), 2U);
    EXPECT_NE(f.all<OverlayElement>().at(0)->popup(), nullptr);
    EXPECT_EQ(f.all<OverlayElement>().at(1)->popup(), nullptr); // a dialog stays in its window
    ask = false;
    open = false;
    f.app.update();
    EXPECT_FALSE(IsWindow(popup));
}

TEST(Sheet, BlocksTheWindowAndGivesTheFocusBack) {
    State<bool> open{false};
    State<std::string> text{""};
    int clicks = 0;
    Fixture f(
       [&] {
           Column([&] {
               TextField(text);
               Button("behind", [&] {
                   ++clicks;
               });
           }) | kWindow
              | Sheet{open, [=] {
                          TextField(text);
                      }};
       },
       {
           .width = 400,
           .height = 300,
       });
    f.window().move_focus(true);
    Visual *first = f.window().focused();
    Point const behind = place_of(f, "behind");
    open = true;
    f.app.update();
    EXPECT_NE(f.window().focused(), first);
    EXPECT_NE(f.window().focused(), nullptr);
    f.click(behind);
    f.key({.key = kEscapeKey});
    EXPECT_EQ(clicks, 0);
    EXPECT_TRUE(open.peek());
    open = false;
    f.app.update();
    EXPECT_EQ(f.window().focused(), first);
}

TEST(Menu, HasTheKeysOfAMenu) {
    std::string log;
    Fixture f(
       [&] {
           Menu("More", [&] {
               MenuItem("One", [&] {
                   log += "one ";
               });
               MenuDivider();
               MenuItem(
                  "No",
                  [&] {
                      log += "no ";
                  },
                  {.disabled = true});
               MenuItem("Two", [&] {
                   log += "two ";
               });
           });
       },
       {
           .width = 400,
           .height = 300,
       });
    f.click(place_of(f, "More"));
    EXPECT_EQ(open_overlays(f), 1U);
    f.key({.key = kDownKey});
    f.key({.key = kDownKey});
    f.key({.key = kReturnKey});
    EXPECT_EQ(log, "two ");
    EXPECT_EQ(open_overlays(f), 0U);
}

TEST(Menu, AClickOutsideClosesAllLevels) {
    Fixture f(
       [] {
           Menu("More", [] {
               SubMenu("Sub", [] {
                   MenuItem("Item", [] {});
               });
           });
       },
       {
           .width = 400,
           .height = 300,
       });
    f.click(place_of(f, "More"));
    f.click(place_of(f, "Sub"));
    EXPECT_EQ(open_overlays(f), 2U);
    f.click({390, 290});
    EXPECT_EQ(open_overlays(f), 0U);
}

TEST(Menu, CanBeLargerThanItsWindow) {
    int clicks = 0;
    Fixture f(
       [&] {
           Menu("More", [&] {
               for (int i = 0; i < 12; ++i) {
                   MenuItem("Item " + std::to_string(i), [&] {
                       ++clicks;
                   });
               }
           });
       },
       {
           .width = 120,
           .height = 80,
       });
    f.click(place_of(f, "More"));
    ASSERT_EQ(open_overlays(f), 1U);
    HWND const popup = f.all<OverlayElement>()[0]->popup()->handle();
    EXPECT_EQ(GetWindow(popup, GW_OWNER), f.window().handle());
    EXPECT_TRUE(GetWindowLongPtrW(popup, GWL_EXSTYLE) & WS_EX_NOACTIVATE);
    RECT frame{};
    GetWindowRect(popup, &frame);
    EXPECT_GT((frame.bottom - frame.top) / f.window().scale(), 200);

    // A click in the native window of the menu, outside of the window of the app.
    Point item = place_of(f, "Item 11");
    if (item.y < 80) {
        item = place_of(f, "Item 0"); // the menu is above its button, because the window is at the bottom of the screen
    }
    EXPECT_TRUE(item.y < 0 || item.y > 80);
    Point const screen = f.window().to_screen(item);
    POINT at{static_cast<LONG>(screen.x), static_cast<LONG>(screen.y)};
    EXPECT_TRUE(PtInRect(&frame, at));
    com_ptr<IRawElementProviderFragment> found; // for a screen reader
    popup_provider(popup).as<IRawElementProviderFragmentRoot>()->ElementProviderFromPoint(
       screen.x,
       screen.y,
       found.put());
    EXPECT_NE(found, nullptr);
    ScreenToClient(popup, &at);
    SendMessageW(
       popup,
       WM_LBUTTONDOWN,
       MK_LBUTTON,
       MAKELPARAM(at.x, at.y));
    SendMessageW(
       popup,
       WM_LBUTTONUP,
       0,
       MAKELPARAM(at.x, at.y));
    f.app.update();
    EXPECT_EQ(clicks, 1);
    EXPECT_EQ(open_overlays(f), 0U);
    EXPECT_FALSE(IsWindow(popup));
}

TEST(Menu, ClosesWithAllLevelsWhenTheUserLeavesTheWindow) {
    Fixture f(
       [] {
           Menu("More", [] {
               SubMenu("Sub", [] {
                   MenuItem("Item", [] {});
               });
           });
       },
       {
           .width = 400,
           .height = 300,
       });
    for (UINT const message : {WM_ACTIVATE, WM_MOVE}) {
        f.click(place_of(f, "More"));
        f.click(place_of(f, "Sub"));
        EXPECT_EQ(open_overlays(f), 2U);
        SendMessageW(
           f.window().handle(),
           message,
           0,
           0);
        f.app.update();
        EXPECT_EQ(open_overlays(f), 0U);
    }
}

TEST(ContextMenu, OpensAtThePointer) {
    int removed = 0;
    Fixture f(
       [&] {
           Fill(Rectangle{}, {}) | ContextMenu{[&] {
               MenuItem("Delete", [&] {
                   ++removed;
               });
           }};
       },
       {
           .width = 400,
           .height = 300,
       });
    f.window().secondary_pressed({150, 100});
    f.app.update();
    Point const item = place_of(f, "Delete");
    EXPECT_NEAR(
       item.x,
       180,
       40);
    EXPECT_NEAR(
       item.y,
       118,
       20);
    f.click(item);
    EXPECT_EQ(removed, 1);
}

TEST(ContextMenu, IsAsLightAsTheThemeOfTheApp) {
    static ColorKey const primary{Color{0.1, 0.1, 0.1}};
    State<bool> dark{false};
    Fixture f(
       [=] {
           ProvideTheme(*dark ? Theme{{primary, Color{0.9, 0.9, 0.9}}} : Theme{}, [] {
               Box([] {
                   Fill(Rectangle{}, {}) | ContextMenu{[] {
                       MenuItem("Delete", [] {});
                   }};
               }) | Foreground{primary};
           });
       },
       {
           .width = 400,
           .height = 300,
       });
    auto const appearance = [&] {
        std::optional<Appearance> found;
        for (FillElement *fill : f.all<FillElement>()) {
            if (auto const *material = std::get_if<Material>(&fill->paint())) {
                found = material->appearance;
            }
        }
        return found;
    };
    f.window().secondary_pressed({150, 100});
    f.app.update();
    EXPECT_EQ(appearance(), Appearance::Light);
    dark = true; // also while the menu is open
    f.app.update();
    EXPECT_EQ(appearance(), Appearance::Dark);
}

TEST(Picker, SelectsFromAMenu) {
    State<int> value{1};
    Fixture f(
       [=] {
           Picker(
              value,
              {
                  {1, "One"},
                  {2, "Two"},
              });
       },
       {
           .width = 400,
           .height = 300,
       });
    f.click({200, 150});
    EXPECT_EQ(open_overlays(f), 1U);
    f.key({.key = kDownKey});
    f.key({.key = kReturnKey});
    EXPECT_EQ(value.peek(), 2);
}

TEST(DatePicker, SelectsADayAndKeepsTheTimeAndTheLimits) {
    using namespace std::chrono;
    sys_seconds const noon = sys_days(2024y / May / 15) + 12h;
    State<sys_seconds> date{noon};
    Fixture f(
       [=] {
           DatePicker(date, {.max = noon + days(7)});
       },
       {
           .width = 500,
           .height = 500,
       });
    f.click({250, 250});
    ASSERT_EQ(open_overlays(f), 1U);
    f.key({.key = kTabKey});
    f.click(place_of(f, "16"));
    EXPECT_EQ(date.peek(), noon + days(1));
    f.click(place_of(f, "25"));
    EXPECT_EQ(date.peek(), noon + days(1)); // after the limit
}

TEST(MenuBar, IsInTheWindowAndListensToItsKeys) {
    int added = 0;
    App app([&] {
        MenuBar([&] {
            SubMenu("File", [&] {
                MenuItem(
                   "New",
                   [&] {
                       ++added;
                   },
                   {.shortcut = Shortcut{"n"}});
            });
        });
        Window(
           {
               .width = 300,
               .height = 200,
           },
           [] {
               Text("content");
           });
    });
    app.update();
    WindowElement &window = *app.windows().at(0);
    MSG const none{};
    EXPECT_TRUE(window.key_pressed(
       {
           .key = "n",
           .command = true,
       },
       none));
    EXPECT_EQ(added, 1);
    window.pointer_pressed({15, 10});
    window.pointer_released({15, 10});
    app.update();
    EXPECT_NE(OverlayElement::front(window), nullptr);
}

TEST(MenuBar, IsOnlyAtTheTop) {
    EXPECT_THROW(Fixture([] {
                     MenuBar([] {});
                 }),
                 std::logic_error);
}

} // namespace composi::ui

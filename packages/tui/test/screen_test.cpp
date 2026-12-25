// The screen with real widgets: the text, the focus, and the keys.
#include "composi/tui/screen.hpp"
#include "composi/tui/widgets.hpp"

#include "composi/composition/composition.hpp"
#include "composi/reactive/drain.hpp"
#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <regex>
#include <string>

namespace composi::tui {
namespace {

/// Returns the screen without escape codes. The focused element is between < and >.
std::string text_of(Screen &screen) {
    std::string text = std::regex_replace(
       screen.render(),
       std::regex("\x1b\\[7m([^\x1b]*)\x1b\\[0m"),
       "<$1>");
    return std::regex_replace(
       text,
       std::regex("\x1b\\[[0-9;]*[A-Za-z]|\r"),
       "");
}

void press(Screen &screen,
           std::string const &key) {
    screen.press(key);
    drain();
}

} // namespace

TEST(Screen, PutsARowSideBySideAndAColumnInLines) {
    Screen screen;
    Composition composition(
       [] {
           Row([] {
               Text("a");
               Column([] {
                   Text("one");
                   Text("two");
               });
               Text("b");
           });
       },
       screen);
    composition.mount();
    EXPECT_EQ(text_of(screen), "a one b\n  two\n");
}

TEST(Screen, MovesTheFocusAndPressesAButton) {
    Screen screen;
    State count{0};
    Composition composition(
       [=] {
           Button("no", [] {});
           Button("add", [=] {
               count = *count + 1;
           });
           Text(std::to_string(*count));
       },
       screen);
    composition.mount();
    EXPECT_EQ(text_of(screen), "<[no]>\n[add]\n0\n");
    press(screen, "\t");
    press(screen, "\r");
    EXPECT_EQ(text_of(screen), "[no]\n<[add]>\n1\n");
    press(screen, "\t"); // past the end: back to the first one
    EXPECT_EQ(text_of(screen), "<[no]>\n[add]\n1\n");
}

TEST(Screen, EditsATextField) {
    Screen screen;
    State value{""};
    State submitted{""};
    Composition composition(
       [=] {
           TextField(
              value,
              "name",
              [=] {
                  submitted = *value;
              });
       },
       screen);
    composition.mount();
    for (std::string const key : {"h", "é", "!", "\x7f", "\x7f", "i"}) {
        press(screen, key);
    }
    EXPECT_EQ(*value, "hi"); // Backspace removes a whole character
    press(screen, "\r");
    EXPECT_EQ(*submitted, "hi");
}

TEST(Screen, TheFocusMovesToANearElementWhenItsElementDisappears) {
    Screen screen;
    State show{true};
    Composition composition(
       [=] {
           Button("a", [] {});
           if (*show) {
               Text("x");
               Button("b", [=] {
                   show = false;
               });
           }
       },
       screen);
    composition.mount();
    press(screen, "\t");
    press(screen, " ");
    EXPECT_EQ(text_of(screen), "<[a]>\n");
}

} // namespace composi::tui

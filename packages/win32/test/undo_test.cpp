// Undoable, with the keys of Windows.
#include "fixture.hpp"

#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

namespace composi::ui {

TEST(Undoable, HasTheKeysOfWindows) {
    State number{1};
    UndoHistory const history;
    Fixture f([=] {
        Text("a") | Undoable{history};
    });
    history.run(
       "Count",
       {number},
       [&] {
           number = 2;
       });
    EXPECT_TRUE(f.key(
       {
           .key = "z",
           .command = true,
       },
       'Z'));
    EXPECT_EQ(number.peek(), 1);
    EXPECT_TRUE(f.key(
       {
           .key = "y",
           .command = true,
       },
       'Y'));
    EXPECT_EQ(number.peek(), 2);
    EXPECT_TRUE(f.key(
       {
           .key = "z",
           .command = true,
       },
       'Z'));
    EXPECT_TRUE(f.key(
       {
           .key = "z",
           .command = true,
           .shift = true,
       },
       'Z'));
    EXPECT_EQ(number.peek(), 2);
}

} // namespace composi::ui

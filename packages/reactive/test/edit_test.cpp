// Changes in place: `+=`, `-=`, and `->`. Reads outside a scope return the newest value.
#include "compose/reactive/drain.hpp"
#include "compose/reactive/scope.hpp"
#include "compose/reactive/state.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

using compose::drain;
using compose::Scope;
using compose::State;

TEST(Edit, TwoWritesInOneHandlerBuildOnEachOther) {
  State count{0};
  count = *count + 1;
  count = *count + 1;
  EXPECT_EQ(*count, 2);
  count += 5;
  count -= 1;
  drain();
  EXPECT_EQ(*count, 6);
}

TEST(Edit, AddsToAString) {
  State text{"a"};
  text += "b";
  text += 'c';
  EXPECT_EQ(*text, "abc");
}

TEST(Edit, AddInAnEffectUsesTheNewestValueAndDoesNotLoop) {
  State count{0};
  Scope effect([&] {
    count += 1;
    count += 1;
  });
  effect.run();
  drain();
  EXPECT_EQ(*count, 2);
}

TEST(Edit, ArrowChangesTheValueAndRunsTheReadersOnce) {
  State list{std::vector<int>{}};
  std::size_t seen = 99;
  int runs = 0;
  Scope reader([&] {
    ++runs;
    seen = (*list).size();
  });
  reader.run();
  list->push_back(1);
  list->push_back(2);
  EXPECT_EQ(seen, 0u); // staged until the drain
  drain();
  EXPECT_EQ(seen, 2u);
  EXPECT_EQ(runs, 2);
}

TEST(Edit, ArrowThatOnlyReadsSubscribesAndWritesNothing) {
  State text{""};
  bool empty = false;
  int runs = 0;
  Scope reader([&] {
    ++runs;
    empty = text->empty();
  });
  reader.run();
  drain();
  EXPECT_TRUE(empty);
  EXPECT_EQ(runs, 1);
  text = "x";
  drain();
  EXPECT_FALSE(empty);
  EXPECT_EQ(runs, 2);
}

// The second `->` holds an old copy, which must not replace the change of the first one.
TEST(Edit, AReadInTheSameStatementKeepsTheChange) {
  State list{std::vector<int>{7}};
  list->push_back(list->front());
  EXPECT_EQ(*list, (std::vector<int>{7, 7}));
  list->at(list->size() - 1) = 8;
  EXPECT_EQ(*list, (std::vector<int>{7, 8}));
}

TEST(Edit, AStatementThatThrowsWritesNothing) {
  struct Account {
    int balance = 10;
    bool operator==(Account const &) const = default;
    void withdraw(int amount) {
      balance -= amount;
      if (balance < 0) {
        throw std::runtime_error("no money");
      }
    }
  };
  State account{Account{}};
  EXPECT_THROW(account->withdraw(20), std::runtime_error);
  EXPECT_EQ((*account).balance, 10);
}

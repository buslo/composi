#include "composi/reactive/binding.hpp"
#include "composi/reactive/drain.hpp"
#include "composi/reactive/scope.hpp"
#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

using composi::Binding;
using composi::drain;
using composi::Scope;
using composi::State;

TEST(Binding, ConstantFormIsNotReactive) {
    Binding<int> b{42};
    EXPECT_FALSE(b.reactive());
    EXPECT_EQ(b.evaluate(), 42);
}

TEST(Binding, ConstantFormDoesNotSubscribe) {
    Binding<int> b{42};
    int runs = 0;
    Scope scope([&] {
        ++runs;
        (void) b.evaluate(); // a constant binding records no read
    });
    scope.run();
    EXPECT_EQ(runs, 1);
    // No cell to write; nothing can re-run it. Asserting it stays put after a drain.
    drain();
    EXPECT_EQ(runs, 1);
}

TEST(Binding, SignalFormIsReactive) {
    State<int> s{7};
    Binding<int> b{s};
    EXPECT_TRUE(b.reactive());
    EXPECT_EQ(b.evaluate(), 7);
}

TEST(Binding, SignalFormEvaluatedInScopeSubscribes) {
    State<int> s{1};
    Binding<int> b{s};
    int seen = -1;
    Scope scope([&] {
        seen = b.evaluate();
    }); // evaluate inside a scope records the dep
    scope.run();
    EXPECT_EQ(seen, 1);

    s = 9; // write -> the subscribed scope is enqueued
    drain();
    EXPECT_EQ(seen, 9);
}

TEST(Binding, ClosureFormIsReactiveAndTracksReads) {
    State<int> a{2};
    State<int> b{3};
    Binding<int> sum{[a = a, b = b] {
        return *a + *b;
    }};
    EXPECT_TRUE(sum.reactive());

    int seen = -1;
    Scope scope([&] {
        seen = sum.evaluate();
    });
    scope.run();
    EXPECT_EQ(seen, 5);

    a = 10;
    drain();
    EXPECT_EQ(seen, 13); // closure re-evaluated; both reads tracked
}

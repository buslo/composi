#include "composi/reactive/binding.hpp"
#include "composi/reactive/derived.hpp"
#include "composi/reactive/drain.hpp"
#include "composi/reactive/scope.hpp"
#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

using composi::Binding;
using composi::Derived;
using composi::derived;
using composi::drain;
using composi::Scope;
using composi::State;

TEST(Derived, ComputesFromInputAndMemoizes) {
    State<int> a{2};
    int computes = 0;
    Derived<int> d = derived([&] {
        ++computes;
        return *a * 10;
    });

    EXPECT_EQ(*d, 20);
    EXPECT_EQ(*d, 20);      // second read is served from the memo
    EXPECT_EQ(computes, 1); // computed once (at construction), not per read
}

TEST(Derived, RecomputesWhenInputChanges) {
    State<int> a{2};
    int computes = 0;
    Derived<int> d = derived([&] {
        ++computes;
        return *a * 10;
    });
    (void) *d;
    EXPECT_EQ(computes, 1);

    a = 3;
    drain();
    EXPECT_EQ(*d, 30);
    EXPECT_EQ(computes, 2);
}

TEST(Derived, EqualRecomputeDoesNotWakeReaders) {
    State<int> a{2};
    Derived<int> sign = derived([&] {
        return *a > 0 ? 1 : 0;
    });

    int readerRuns = 0;
    Scope reader([&] {
        ++readerRuns;
        (void) *sign; // subscribe to the derived's cell
    });
    reader.run();
    EXPECT_EQ(readerRuns, 1);

    a = 5; // input changed, derived value unchanged (still 1) -> reader NOT re-run
    drain();
    EXPECT_EQ(readerRuns, 1);

    a = -4; // derived value changed (1 -> 0) -> reader re-run
    drain();
    EXPECT_EQ(readerRuns, 2);
}

TEST(Derived, ChainedDerivedCascades) {
    State<int> a{1};
    Derived<int> twice = derived([&] {
        return *a * 2;
    });
    Derived<int> plusOne = derived([&] {
        return *twice + 1;
    });

    EXPECT_EQ(*plusOne, 3);
    a = 10;
    drain();
    EXPECT_EQ(*plusOne, 21); // a -> twice -> plusOne cascade settles
}

TEST(Derived, PeekReadsWithoutSubscribing) {
    State<int> a{2};
    Derived<int> d = derived([&] {
        return *a * 10;
    });

    int runs = 0;
    int seen = -1;
    Scope reader([&] {
        ++runs;
        seen = d.peek(); // untracked -> no dependency on d
    });
    reader.run();
    EXPECT_EQ(seen, 20);
    EXPECT_EQ(runs, 1);

    a = 3; // d recomputes to 30, but the reader only peeked -> not subscribed
    drain();
    EXPECT_EQ(runs, 1);
    EXPECT_EQ(d.peek(), 30); // peek sees the recomputed value
}

TEST(Binding, DerivedFormIsReactive) {
    State<int> a{4};
    Derived<int> d = derived([&] {
        return *a + 1;
    });
    Binding<int> b{d};
    EXPECT_TRUE(b.reactive());

    int seen = -1;
    Scope scope([&] {
        seen = b.evaluate();
    });
    scope.run();
    EXPECT_EQ(seen, 5);

    a = 9;
    drain();
    EXPECT_EQ(seen, 10);
}

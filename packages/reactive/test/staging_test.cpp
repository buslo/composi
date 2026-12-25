#include "composi/reactive/drain.hpp"
#include "composi/reactive/scope.hpp"
#include "composi/reactive/staging.hpp"
#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

// Staged State writes: `state = v` stages into the cell's pending
// slot; every read in a scope returns the COMMITTED value until commit_staged() (run by drain()) moves
// pending -> committed and invalidates subscribers on a real change. This is the A->B frame
// semantic: within a frame all reads see A; B becomes visible at the barrier.

using composi::commit_staged;
using composi::drain;
using composi::Scope;
using composi::State;

TEST(Staging, WriteIsStagedUntilDrain) {
    State<int> s{1};
    int seen = -1;
    int peeked = -1;
    Scope reader([&] {
        seen = *s;
        peeked = s.peek();
    });
    s = 2;
    reader.run();
    EXPECT_EQ(seen, 1); // a scope reads the committed value: the write has not applied yet
    EXPECT_EQ(peeked, 1);
    drain();
    EXPECT_EQ(seen, 2);
    EXPECT_EQ(peeked, 2);
}

TEST(Staging, CommitStagedAppliesWithoutFullDrain) {
    State<int> s{1};
    s = 2;
    commit_staged(); // the commit alone, without a run of the scopes
    EXPECT_EQ(*s, 2);
}

TEST(Staging, DrainCommitsThenRunsSubscribers) {
    State<int> s{1};
    int runs = 0;
    int seen = -1;
    Scope scope([&] {
        ++runs;
        seen = *s;
    });
    scope.run();
    EXPECT_EQ(runs, 1);
    EXPECT_EQ(seen, 1);

    s = 2;
    EXPECT_EQ(runs, 1); // staged: no invalidate at write time
    drain();
    EXPECT_EQ(runs, 2); // commit invalidated -> scope re-ran with the committed value
    EXPECT_EQ(seen, 2);
}

TEST(Staging, EqualWriteDoesNotInvalidate) {
    State<int> s{1};
    int runs = 0;
    Scope scope([&] {
        ++runs;
        (void) *s;
    });
    scope.run();

    s = 1; // equal to committed: the equality gate drops it at stage time
    drain();
    EXPECT_EQ(runs, 1);
}

TEST(Staging, RevertedWriteDoesNotInvalidate) {
    State<int> s{1};
    int runs = 0;
    Scope scope([&] {
        ++runs;
        (void) *s;
    });
    scope.run();

    s = 2; // staged
    s = 1; // reverted to the committed value before the barrier
    drain();
    EXPECT_EQ(runs, 1); // commit-time gate: committed never actually changed
    EXPECT_EQ(*s, 1);
}

TEST(Staging, LastWriteWinsWithinFrame) {
    State<int> s{1};
    int runs = 0;
    int seen = -1;
    Scope scope([&] {
        ++runs;
        seen = *s;
    });
    scope.run();

    s = 2;
    s = 3; // same frame: last write wins, one commit, one re-run
    drain();
    EXPECT_EQ(runs, 2);
    EXPECT_EQ(seen, 3);
}

TEST(Staging, WriteDuringDrainConvergesInSameDrain) {
    // A scope that writes State when it runs (an effect-shaped sink): the staged write is
    // committed by a follow-up pass of the SAME drain, so downstream readers settle without a
    // second drain() call.
    State<int> a{0};
    State<int> b{0};
    int b_seen = -1;
    Scope writer([&] {
        b = *a + 10;
    }); // reads a, stages b
    Scope reader([&] {
        b_seen = *b;
    });
    writer.run();
    drain(); // settle the initial b write staged by writer.run()
    reader.run();
    EXPECT_EQ(b_seen, 10);

    a = 5;
    drain();
    EXPECT_EQ(*b, 15);
    EXPECT_EQ(b_seen, 15); // reader re-ran inside the same drain
}

TEST(Staging, PerStepCommitMakesStepsSequentialTransactions) {
    // The fixed-step contract: each sim step ends with
    // commit_staged(), so step N+1 reads step N's results. Without the per-step barrier, two
    // catch-up steps would both read the same committed value and last-write-wins would lose a
    // step (x += 1 twice -> 1, not 2).
    State<int> x{0};
    auto step = [&] {
        x = x.peek() + 1;
        commit_staged();
    };
    step();
    step(); // a 2-step catch-up frame
    EXPECT_EQ(*x, 2);
}

TEST(Staging, StagedCellDyingBeforeCommitIsSafe) {
    {
        State<int> tmp{0};
        tmp = 1; // staged, then every handle (and the cell) dies before any commit
    }
    drain(); // must not touch the dead cell
    SUCCEED();
}

#include "composi/reactive/drain.hpp"
#include "composi/reactive/scope.hpp"
#include "composi/reactive/staging.hpp"
#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>

using composi::commit_staged;
using composi::drain;
using composi::recompose;
using composi::Scope;
using composi::set_recompose_listener;
using composi::State;

TEST(State, HoldsInitialValue) {
    State<int> count{5};
    EXPECT_EQ(*count, 5);
}

TEST(State, WriteUpdatesValue) {
    State<int> count{5};
    count = 7;
    EXPECT_EQ(*count, 7); // no scope runs, so the read returns the newest value
    commit_staged();
    EXPECT_EQ(*count, 7);
}

TEST(State, PeekReadsWithoutSubscribing) {
    State<int> count{1};
    int runs = 0;
    int seen = -1;
    Scope scope([&] {
        ++runs;
        seen = count.peek(); // untracked read -> no dependency on count
    });
    scope.run();
    EXPECT_EQ(runs, 1);
    EXPECT_EQ(seen, 1);

    count = 9; // a write
    drain();
    EXPECT_EQ(runs, 1);         // scope was NOT subscribed -> not re-run
    EXPECT_EQ(count.peek(), 9); // peek still returns the current value
}

TEST(Reactive, WriteRerunsSubscribedScope) {
    State<int> count{0};
    int runs = 0;
    int observed = -1;

    Scope scope([&] {
        ++runs;
        observed = *count; // read subscribes this scope
    });
    scope.run();
    EXPECT_EQ(runs, 1);
    EXPECT_EQ(observed, 0);

    count = 5; // invalidate -> enqueue the subscribed scope
    drain();   // flush -> scope re-runs
    EXPECT_EQ(runs, 2);
    EXPECT_EQ(observed, 5);
}

TEST(Reactive, EqualWriteDoesNotRerun) {
    State<int> count{5};
    int runs = 0;
    Scope scope([&] {
        ++runs;
        (void) *count;
    });
    scope.run();
    EXPECT_EQ(runs, 1);

    count = 5; // same value -> equality gate skips invalidation
    drain();
    EXPECT_EQ(runs, 1);
}

TEST(Reactive, StopReadingDropsSubscription) {
    State<bool> show{true};
    State<int> value{0};
    int valueReads = 0;
    Scope scope([&] {
        if (*show) {
            (void) *value;
            ++valueReads;
        }
    });
    scope.run();
    EXPECT_EQ(valueReads, 1);

    show = false; // re-run reads only `show`; `value` subscription dropped
    drain();
    EXPECT_EQ(valueReads, 1);

    value = 99; // scope no longer subscribes value -> not re-run
    drain();
    EXPECT_EQ(valueReads, 1);
}

TEST(Reactive, FanOutRerunsAllSubscribers) {
    State<int> count{0};
    int a = 0;
    int b = 0;
    Scope sa([&] {
        ++a;
        (void) *count;
    });
    Scope sb([&] {
        ++b;
        (void) *count;
    });
    sa.run();
    sb.run();
    EXPECT_EQ(a, 1);
    EXPECT_EQ(b, 1);

    count = 1;
    drain();
    EXPECT_EQ(a, 2);
    EXPECT_EQ(b, 2);
}

TEST(Reactive, CoalescesRepeatedWrites) {
    State<int> count{0};
    int runs = 0;
    Scope scope([&] {
        ++runs;
        (void) *count;
    });
    scope.run();

    count = 1;
    count = 2;
    count = 3; // three writes coalesce to one pending recompose
    drain();
    EXPECT_EQ(runs, 2);
    EXPECT_EQ(*count, 3);
}

TEST(Reactive, TwoStatesCoalesceToOneRerun) {
    State<int> a{0};
    State<int> b{0};
    int runs = 0;
    Scope scope([&] {
        ++runs;
        (void) *a;
        (void) *b;
    });
    scope.run();

    a = 1;
    b = 1; // distinct states, one subscriber -> one re-run
    drain();
    EXPECT_EQ(runs, 2);
}

TEST(Reactive, CascadeSettles) {
    State<int> src{0};
    State<int> mirror{0};
    int mirrorRuns = 0;
    Scope producer([&] {
        mirror = *src;
    }); // reads src, writes mirror
    Scope consumer([&] {
        ++mirrorRuns;
        (void) *mirror;
    });
    consumer.run(); // subscribe mirror
    producer.run(); // subscribe src; mirror=0 (gated, no change)
    EXPECT_EQ(mirrorRuns, 1);

    src = 7; // producer dirty -> runs -> mirror=7 -> consumer dirty -> runs
    drain();
    EXPECT_EQ(*mirror, 7);
    EXPECT_EQ(mirrorRuns, 2);
}

TEST(Reactive, RunawayLoopThrows) {
    State<int> n{0};
    Scope scope([&] {
        int v = *n;
        n = v + 1; // writes a state it reads -> re-dirties itself forever
    });
    scope.run(); // enqueues itself
    EXPECT_THROW(drain(), std::runtime_error);
}

TEST(Reactive, ScopeDestroyedBeforeCellNoDangle) {
    State<int> count{0};
    {
        Scope scope([&] {
            (void) *count;
        });
        scope.run(); // subscribes count
    } // ~Scope unsubscribes from count's subscriber list

    count = 1; // invalidate must not touch the destroyed scope
    drain();   // no live subscribers -> no-op, no dangle
    SUCCEED();
}

TEST(Reactive, CellDestroyedBeforeScopeNoDangle) {
    std::unique_ptr<State<int>> cell;
    Scope scope([&] {
        if (cell) {
            (void) **cell;
        }
    });
    cell = std::make_unique<State<int>>(0);
    scope.run();  // subscribes the cell
    cell.reset(); // ~CellBase removes itself from scope's read set
    // scope destroyed at test end: clear_reads must not deref the dead cell
    SUCCEED();
}

// The first write on an idle runtime calls the listener. The writes after it do not.
TEST(Reactive, RecomposeListenerFiresForAnyWrite) {
    int notified = 0;
    set_recompose_listener([&] {
        ++notified;
    });

    State<int> n{0};
    Scope scope([&] {
        (void) *n;
    }); // a scope reads n
    scope.run();

    n = 1; // idle runtime: the listener fires once
    EXPECT_EQ(notified, 1);
    n = 2; // already busy: coalesced
    EXPECT_EQ(notified, 1);

    recompose(); // flush (commits + re-runs the scope)
    n = 3;       // empty again -> edge -> fires
    EXPECT_EQ(notified, 2);

    set_recompose_listener({});
}

// Without a scope, as in an event handler, a read returns the newest value.
TEST(State, TwoWritesInOneHandlerBuildOnEachOther) {
    State count{0};
    count = *count + 1;
    count = *count + 1;
    EXPECT_EQ(*count, 2);
    drain();
    EXPECT_EQ(*count, 2);
}

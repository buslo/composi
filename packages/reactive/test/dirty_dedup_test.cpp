// A scope that reads several changed cells is queued once and runs once.
#include "composi/reactive/drain.hpp"
#include "composi/reactive/scope.hpp"
#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

using composi::drain;
using composi::Scope;
using composi::State;

namespace {

// A scope reading three cells, all committed in one drain, runs exactly once that drain.
TEST(DirtyDedup, ScopeOnManyCellsRunsOncePerBarrier) {
    State<int> a{0};
    State<int> b{0};
    State<int> c{0};
    int runs = 0;

    Scope sink(
       [&] {
           (void) *a;
           (void) *b;
           (void) *c;
           ++runs;
       });
    sink.run(); // subscribe to all three; runs == 1
    ASSERT_EQ(runs, 1);

    a = 1; // three writes to three cells the one sink reads — all staged this frame
    b = 2;
    c = 3;
    drain(); // the sink runs ONCE for the batch, not once per dirtied cell

    EXPECT_EQ(runs, 2); // exactly one re-run (mount + this drain)
}

// After running, the flag is cleared so a LATER write re-enqueues + re-runs the scope.
TEST(DirtyDedup, ScopeReDirtiesAfterRunning) {
    State<int> a{0};
    int runs = 0;
    Scope sink([&] {
        (void) *a;
        ++runs;
    });
    sink.run();
    ASSERT_EQ(runs, 1);

    a = 1;
    drain();
    EXPECT_EQ(runs, 2); // first re-run

    a = 2; // a NEW write after the queue drained — the flag must have cleared
    drain();
    EXPECT_EQ(runs, 3); // re-enqueued + re-ran (would be stuck at 2 if the queued_ flag never cleared)
}

} // namespace

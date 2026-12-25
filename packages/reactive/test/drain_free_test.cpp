// Re-entrant free of a scope PENDING in the CURRENT drain batch (scene-switch crash, 2026-06-30).
//
// drain_topological()/drain_cascade() do `batch.swap(g_dirty)` then loop the raw `Scope*` in the
// local batch. Running ONE scope's body can re-entrantly DESTROY another scope that is still pending
// later in the same batch (a scene-switch reconcile frees the old subtree's scopes mid-drain). ~Scope
// scrubs g_dirty + g_main_dirty — but the batch was ALREADY swapped out of g_dirty, so the dangling
// Scope* survives in the local batch. The loop then reaches it and writes its queued_ flag
// (clear_queued) on freed memory: heap-use-after-free (ASan WRITE of size 1 into a freed Scope).
//
// Repro: two scopes A,B both dirtied by one write (same batch). A's body frees B (a despawn). The
// drain must NOT touch B's freed pointer — B is scrubbed from the live batch at ~Scope, so the loop
// skips it. Asserted under BOTH drain policies (topological is the one the field crash hit; cascade
// shares the swapped-batch hazard).

#include "composi/reactive/drain.hpp"
#include "composi/reactive/scope.hpp"
#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <memory>

namespace composi {
namespace {

struct PolicyGuard {
    explicit PolicyGuard(DrainPolicy p) {
        set_drain_policy(p);
    }
    ~PolicyGuard() {
        set_drain_policy(DrainPolicy::Cascade);
    }
};

void scope_freed_mid_batch_does_not_dangle(DrainPolicy policy) {
    PolicyGuard guard{policy};

    State<int> s{0};
    int a_runs = 0;
    int b_runs = 0;

    // B is owned by a unique_ptr so A can free it at the controlled moment. Both A and B read `s`, so a
    // single write to `s` enqueues BOTH into the same drain batch.
    std::unique_ptr<Scope> b;

    // A is created + subscribed FIRST so it sorts before B in the batch (State-only reads have no topo
    // edge, so order == enqueue order == subscribe order). A reads `s` (dirtied by the write) and, on
    // its RE-run during the drain, frees B — exactly the re-entrant teardown a scene switch does
    // (destroy_instance -> ~Scope -> delete) while B is still PENDING later in the same batch. Gated on
    // a_runs so the initial subscribe run does not free B (B must survive to be co-dirtied).
    Scope a([&] {
        (void) *s;
        ++a_runs;
        if (a_runs >= 2 && b) {
            b.reset(); // free the pending sibling scope mid-drain (the re-entrant despawn)
        }
    });
    a.run(); // initial subscribe; a_runs == 1, B not yet created

    b = std::make_unique<Scope>([&] {
        (void) *s;
        ++b_runs;
    });
    b->run(); // initial subscribe; b_runs == 1
    EXPECT_EQ(b_runs, 1);

    s = 1;   // dirties both A and B into one batch (A before B)
    drain(); // running A frees B; the loop must NOT walk B's freed Scope* (ASan catches the UAF)

    // B was freed before the drain reached it, so it must not have re-run.
    EXPECT_EQ(b_runs, 1);
    EXPECT_EQ(b, nullptr);
}

TEST(DrainFree, ScopeFreedMidBatchTopologicalDoesNotDangle) {
    scope_freed_mid_batch_does_not_dangle(DrainPolicy::Topological);
}

TEST(DrainFree, ScopeFreedMidBatchCascadeDoesNotDangle) {
    scope_freed_mid_batch_does_not_dangle(DrainPolicy::Cascade);
}

} // namespace
} // namespace composi

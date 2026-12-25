#include "composi/reactive/derived.hpp"
#include "composi/reactive/drain.hpp"
#include "composi/reactive/scope.hpp"
#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <stdexcept>
#include <string>
#include <vector>

namespace composi {
namespace {

// RAII guard: select a drain policy for the test body, restore the default (cascade) after, so
// policy never leaks across tests (mirrors the scheduler's set_current/clear discipline).
struct PolicyGuard {
    explicit PolicyGuard(DrainPolicy p) {
        set_drain_policy(p);
    }
    ~PolicyGuard() {
        set_drain_policy(DrainPolicy::Cascade);
    }
};

int count(std::vector<std::string> const &log,
          std::string const &what) {
    return static_cast<int>(std::count(
       log.begin(),
       log.end(),
       what));
}
int position(std::vector<std::string> const &log,
             std::string const &what) {
    auto it = std::find(
       log.begin(),
       log.end(),
       what);
    return it == log.end() ? -1 : static_cast<int>(it - log.begin());
}

// The glitch scenario: a consumer reads BOTH a source State and a Derived OF that source. Writing
// the source enqueues the derived AND the consumer in the same batch. Arbitrary order may run the
// consumer first (seeing a stale derived, then re-running); topo order must run the derived first,
// the consumer once, observing a consistent value.
TEST(TopoDrain, ProducerRunsBeforeConsumerExactlyOnce) {
    PolicyGuard guard{DrainPolicy::Topological};

    State<int> s{1};
    std::vector<std::string> log;

    Derived<int> a = derived([&] {
        log.push_back("A");
        return *s * 10;
    }); // runs once at construction (logs one "A"), subscribes s

    int seen_a = -1;
    int seen_s = -1;
    Scope consumer([&] {
        log.push_back("B");
        seen_a = *a; // subscribes the derived
        seen_s = *s; // subscribes the source directly -> dirtied by the same write
    });
    consumer.run(); // initial subscribe

    log.clear();
    s = 2; // enqueues both A's recompute scope and the consumer
    drain();

    EXPECT_EQ(count(log, "A"), 1);                     // derived recomputed once
    EXPECT_EQ(count(log, "B"), 1);                     // consumer ran once (no glitch re-run)
    EXPECT_LT(position(log, "A"), position(log, "B")); // producer before consumer
    EXPECT_EQ(seen_a, 20);                             // consumer saw the FINAL derived value
    EXPECT_EQ(seen_s, 2);                              // consistent with the final source
}

// Two unrelated source->consumer pairs dirtied together: the grouping/ordering path must run both
// consumers exactly once (independent components are not dropped or merged).
TEST(TopoDrain, IndependentDirtyScopesBothRunOnce) {
    PolicyGuard guard{DrainPolicy::Topological};

    State<int> x{0};
    State<int> y{0};
    int x_runs = 0;
    int y_runs = 0;

    Scope cx([&] {
        ++x_runs;
        (void) *x;
    });
    Scope cy([&] {
        ++y_runs;
        (void) *y;
    });
    cx.run();
    cy.run();

    x = 1;
    y = 1;
    drain();

    EXPECT_EQ(x_runs, 2); // initial + one re-run
    EXPECT_EQ(y_runs, 2);
}

// A scope that writes a State it also read re-dirties itself every run, so the drain never
// converges. Both policies must hit the pass cap and throw the "maximum update depth exceeded"
// error (the React-style runaway guard). Under Topological this exercises the cap specifically:
// a State cell has no producer, so there is no edge and no cycle — only re-dirtying across
// passes — which is exactly the case the cap (and not the cycle error) is for.
void expect_maximum_update_depth(DrainPolicy policy) {
    PolicyGuard guard{policy};

    State<int> s{0};
    int runs = 0;
    Scope feedback([&] {
        ++runs;
        s = *s + 1; // read + write the same cell: re-enqueues this scope every run
    });
    feedback.run(); // initial run subscribes and enqueues the first re-run
    runs = 0;

    try {
        drain();
        FAIL() << "drain() should have thrown the runaway guard";
    } catch (std::runtime_error const &e) {
        EXPECT_NE(std::string(e.what()).find("maximum update depth exceeded"), std::string::npos)
           << "actual message: "
           << e.what();
    }
    EXPECT_EQ(runs, 100); // one run per pass; the cap throws at the top of pass 101
}

TEST(DrainRunaway, CascadeThrowsMaximumUpdateDepth) {
    expect_maximum_update_depth(DrainPolicy::Cascade);
}

TEST(DrainRunaway, TopologicalThrowsMaximumUpdateDepth) {
    expect_maximum_update_depth(DrainPolicy::Topological);
}

} // namespace
} // namespace composi

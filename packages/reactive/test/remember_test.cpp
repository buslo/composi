#include "composi/reactive/drain.hpp"
#include "composi/reactive/remember.hpp"
#include "composi/reactive/scope.hpp"
#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

using composi::drain;
using composi::key;
using composi::remember;
using composi::Scope;
using composi::State;

TEST(Remember, RunsFactoryOncePersistsValue) {
    int calls = 0;
    std::shared_ptr<int> first;
    Scope scope([&] {
        auto p = remember([&] {
            ++calls;
            return std::make_shared<int>(42);
        });
        if (!first) {
            first = p;
        }
        EXPECT_EQ(p, first); // same value returned across runs
    });

    scope.run();
    EXPECT_EQ(calls, 1);
    scope.run();
    EXPECT_EQ(calls, 1); // factory not called again; slot persisted
}

TEST(Remember, UseStatePersistsValueAcrossReruns) {
    int seen = -1;
    std::optional<State<int>> keep;
    Scope scope([&] {
        State count{0};
        if (!keep) {
            keep.emplace(count); // copy shares the same cell
        }
        seen = *count;
    });

    scope.run();
    EXPECT_EQ(seen, 0);

    (*keep) = 5; // mutate the persisted cell (staged; Main-tagged — the scope read it)
    drain();     // the barrier: commits the routed write (and re-runs the subscribed scope)
    scope.run();
    EXPECT_EQ(seen, 5); // State returned the SAME cell, value retained
}

TEST(Remember, DistinctCallSitesGetDistinctSlots) {
    int av = -1;
    int bv = -1;
    Scope scope([&] {
        State a{1};
        State b{2}; // different source line -> different slot
        av = *a;
        bv = *b;
    });

    scope.run();
    EXPECT_EQ(av, 1);
    EXPECT_EQ(bv, 2); // if slots collided, b would reuse a's slot (value 1)
}

TEST(Remember, OccurrenceDisambiguatesRepeatedCallSite) {
    int xv = -1;
    int yv = -1;
    std::optional<State<int>> keepX;
    auto cell = [&] {
        return State{7};
    }; // single State call site

    Scope scope([&] {
        auto x = cell(); // occurrence 0 at that site
        auto y = cell(); // occurrence 1 at that site -> independent slot
        if (!keepX) {
            keepX.emplace(x);
        }
        xv = *x;
        yv = *y;
    });

    scope.run();
    EXPECT_EQ(xv, 7);
    EXPECT_EQ(yv, 7);

    (*keepX) = 99; // mutate the first occurrence only (staged; Main-routed)
    drain();
    scope.run();
    EXPECT_EQ(xv, 99); // first slot retained the mutation
    EXPECT_EQ(yv, 7);  // second slot is independent (no collision)
}

TEST(Remember, KeyNamespacesSlots) {
    int av = -1;
    int bv = -1;
    std::optional<State<int>> keepA;
    auto cell = [&](int &out, std::optional<State<int>> *keep) {
        State s{0}; // same call site under both keys
        if (keep != nullptr && !*keep) {
            keep->emplace(s);
        }
        out = *s;
    };

    Scope scope([&] {
        key(std::string("a"), [&] {
            cell(av, &keepA);
        });
        key(std::string("b"), [&] {
            cell(bv, nullptr);
        }); // distinct group -> distinct slot
    });

    scope.run();
    EXPECT_EQ(av, 0);
    EXPECT_EQ(bv, 0);

    (*keepA) = 5; // mutate the "a"-group slot (staged; Main-routed)
    drain();
    scope.run();
    EXPECT_EQ(av, 5); // "a" slot retained
    EXPECT_EQ(bv, 0); // "b" slot independent
}

TEST(Remember, SlotsAreScopeLocal) {
    int aCalls = 0;
    int bCalls = 0;
    Scope a([&] {
        remember([&] {
            ++aCalls;
            return 1;
        });
    });
    Scope b([&] {
        remember([&] {
            ++bCalls;
            return 1;
        });
    });

    a.run();
    b.run();
    EXPECT_EQ(aCalls, 1);
    EXPECT_EQ(bCalls, 1);

    a.run();              // re-run A
    EXPECT_EQ(aCalls, 1); // A's slot hit
    EXPECT_EQ(bCalls, 1); // B untouched
}

// Unmounted == state lost: a slot not visited on a run is swept, so a conditionally-skipped
// (or looped-out) remember resets to a fresh value when it reappears.
TEST(Remember, SkippedSlotResetsWhenItReappears) {
    bool include = true;
    int bFactory = 0;
    Scope scope([&] {
        (void) State{0}; // an always-present hook before the conditional one
        if (include) {
            (void) remember([&] {
                ++bFactory;
                return 0;
            });
        }
    });

    scope.run(); // include -> b's slot created
    EXPECT_EQ(bFactory, 1);
    scope.run(); // include -> b reused, factory not called again
    EXPECT_EQ(bFactory, 1);

    include = false;
    scope.run(); // b skipped this run -> its slot is swept (unmounted)

    include = true;
    scope.run(); // b reappears -> fresh slot -> factory runs again (state was lost)
    EXPECT_EQ(bFactory, 2);
}

// Sweeping the conditional slot must not disturb the always-present sibling slot's state.
TEST(Remember, SweepPreservesStillVisitedSlots) {
    bool include = true;
    std::optional<State<int>> keep;
    int seen = -1;
    Scope scope([&] {
        State a{0}; // always present
        if (!keep) {
            keep.emplace(a);
        }
        seen = *a;
        if (include) {
            (void) State{123}; // conditional sibling
        }
    });

    scope.run();
    (*keep) = 7;
    drain(); // the staged (Main-routed) write commits at the barrier
    include = false;
    scope.run();        // conditional slot swept; `a` still visited
    EXPECT_EQ(seen, 7); // `a` retained its value
}

TEST(Remember, OutsideActiveScopeThrows) {
    EXPECT_THROW((void) remember([] {
                     return 0;
                 }),
                 std::runtime_error);
    EXPECT_THROW(key(1, [] {}), std::runtime_error);
}

TEST(StateDeclaration, OutsideAScopeEachStateIsNew) {
    auto const make = [] {
        return State{1};
    };
    State a = make();
    State b = make();
    a = 2;
    drain();
    EXPECT_EQ(*a, 2);
    EXPECT_EQ(*b, 1);
}

TEST(StateDeclaration, ACopyIsTheSameState) {
    State a{1};
    State b{a};
    b = 2;
    drain();
    EXPECT_EQ(*a, 2);
}

TEST(StateDeclaration, ALiteralHoldsAString) {
    State name{"a"};
    static_assert(std::is_same_v<decltype(name), State<std::string>>);
    EXPECT_EQ(*name, "a");
}

// Two models from one factory must not share a cell, also when the second one comes in a later run.
TEST(StateDeclaration, EachRememberedModelOwnsItsState) {
    struct Model {
        State<int> count{0};
        State<std::string> name{"x"};
    };
    State size{1};
    std::vector<State<int>> counts;
    Scope scope([&] {
        counts.clear();
        for (int id = 0; id < *size; ++id) {
            key(id, [&] {
                counts.push_back(remember([] {
                                     return Model{};
                                 }).count);
            });
            Model &unkeyed = remember([] {
                return Model{};
            });
            counts.push_back(unkeyed.count);
        }
    });
    scope.run();
    counts[0] = 7;
    counts[1] = 8;
    size = 2;
    drain();
    ASSERT_EQ(counts.size(), 4u);
    EXPECT_EQ(*counts[0], 7);
    EXPECT_EQ(*counts[1], 8);
    EXPECT_EQ(*counts[2], 0);
    EXPECT_EQ(*counts[3], 0);
}

// Effect(): the owner scope keeps the effect, and the effect runs again only for its own reads.
#include "composi/reactive/drain.hpp"
#include "composi/reactive/effect.hpp"
#include "composi/reactive/remember.hpp"
#include "composi/reactive/scope.hpp"
#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <functional>
#include <memory>
#include <string>
#include <vector>

using composi::drain;
using composi::Effect;
using composi::remember;
using composi::Scope;
using composi::State;

// Mount runs the sink once under the owner scope; a dep change re-runs it fine-grained; a COARSE
// recompose of the owner does NOT re-run it (the slot already holds the sink — re-call is a no-op).
TEST(Effect, RunsOnceMountReRunsOnDepNotOnCoarseRecompose) {
    State<int> n{0};
    auto dep = n;
    std::vector<std::string> log;

    Scope owner([&] {
        Effect([&]() -> std::function<void()> {
            (void) *dep; // subscribe n
            log.push_back("body");
            return [&] {
                log.push_back("cleanup");
            };
        });
    });

    owner.run(); // mount
    EXPECT_EQ(log, (std::vector<std::string>{"body"}));

    n = 1;
    drain(); // dep change -> cleanup(prev) then body(next), independent of the owner
    EXPECT_EQ(log, (std::vector<std::string>{
                       "body",
                       "cleanup",
                       "body",
                   }));

    owner.run(); // COARSE recompose of the owner: sink must NOT re-run (re-call no-op)
    EXPECT_EQ(log, (std::vector<std::string>{
                       "body",
                       "cleanup",
                       "body",
                   }));
}

// Unmount (owner scope destroyed) runs the pending cleanup exactly once.
TEST(Effect, TeardownOnUnmountRunsCleanupOnce) {
    State<int> n{0};
    auto dep = n;
    std::vector<std::string> log;

    auto owner = std::make_unique<Scope>([&] {
        Effect([&]() -> std::function<void()> {
            (void) *dep;
            log.push_back("body");
            return [&] {
                log.push_back("cleanup");
            };
        });
    });
    owner->run();
    EXPECT_EQ(log, (std::vector<std::string>{"body"}));

    owner.reset(); // unmount -> slot table destroyed -> sink ~Scope -> cleanup once
    EXPECT_EQ(log, (std::vector<std::string>{"body", "cleanup"}));
}

// A conditional Effect whose call site stops being reached is swept (its slot is not visited
// this run) and its cleanup runs — the same teardown the modifier form gets from node unmount.
TEST(Effect, ConditionalRemovalSweepsAndCleansUp) {
    State<int> n{0};
    auto dep = n;
    std::vector<std::string> log;
    bool include = true;

    Scope owner([&] {
        if (include) {
            Effect([&]() -> std::function<void()> {
                (void) *dep;
                log.push_back("body");
                return [&] {
                    log.push_back("cleanup");
                };
            });
        }
    });

    owner.run();
    EXPECT_EQ(log, (std::vector<std::string>{"body"}));

    include = false;
    owner.run(); // call site skipped -> slot swept -> cleanup
    EXPECT_EQ(log, (std::vector<std::string>{"body", "cleanup"}));

    n = 1;
    drain(); // the sink is gone: no dangling re-run
    EXPECT_EQ(log, (std::vector<std::string>{"body", "cleanup"}));
}

// The new captures arrive only when a key changes. The old cleanup runs first.
TEST(Effect, AChangedKeyStartsTheEffectAgain) {
    int id = 1;
    std::vector<std::string> log;
    Scope owner([&] {
        Effect(id, [&log, id] {
            log.push_back("open " + std::to_string(id));
            return [&log, id] {
                log.push_back("close " + std::to_string(id));
            };
        });
    });

    owner.run();
    owner.run(); // the same id
    EXPECT_EQ(log, (std::vector<std::string>{"open 1"}));

    id = 2;
    owner.run();
    EXPECT_EQ(log, (std::vector<std::string>{
                       "open 1",
                       "close 1",
                       "open 2",
                   }));
}

// A State as a key compares the identity of the State. The effect reads the value itself.
TEST(Effect, AStateKeyComparesItsIdentity) {
    State<int> a{1};
    State<int> b{1};
    State<int> const *source = &a;
    int runs = 0;
    Scope owner([&] {
        State const state = *source;
        Effect(state, [&runs, state] {
            (void) *state;
            ++runs;
        });
    });
    owner.run();
    a = 5;
    drain();
    owner.run();
    EXPECT_EQ(runs, 2);

    source = &b;
    owner.run();
    EXPECT_EQ(runs, 3);
    a = 6;
    drain();
    EXPECT_EQ(runs, 3); // it no longer reads a
}

TEST(Effect, CleanupCanUseTheOtherSlotsOfItsScope) {
    std::string seen;
    bool include = true;
    auto const body = [&] {
        if (!include) {
            return;
        }
        State state{std::string(40, 's')};
        std::string &remembered = remember([] {
            return std::string(40, 'r');
        });
        Effect([&seen, &remembered, state] {
            return [&seen, &remembered, state] {
                seen = state.peek() + remembered;
            };
        });
    };
    std::string const expected = std::string(40, 's') + std::string(40, 'r');

    auto owner = std::make_unique<Scope>(body);
    owner->run();
    include = false;
    owner->run(); // the sweep
    EXPECT_EQ(seen, expected);

    seen.clear();
    include = true;
    owner->run();
    owner.reset(); // the destruction
    EXPECT_EQ(seen, expected);
}

TEST(Effect, AnyOfSeveralKeysStartsTheEffectAgain) {
    int a = 1;
    std::string b = "x";
    bool c = false;
    int runs = 0;
    Scope owner([&] {
        Effect(
           a,
           b,
           c,
           [&runs] {
               ++runs;
           });
    });
    owner.run();
    owner.run();
    EXPECT_EQ(runs, 1);
    b = "y";
    owner.run();
    EXPECT_EQ(runs, 2);
    c = true;
    owner.run();
    EXPECT_EQ(runs, 3);
}

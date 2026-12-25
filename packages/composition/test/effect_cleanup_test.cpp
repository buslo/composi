// The cleanup of an effect runs before each new run, and once when the node dies.
#include "composi/composition/effect.hpp"
#include "composi/composition/instance.hpp"
#include "composi/composition/node.hpp"
#include "composi/composition/reconcile.hpp"
#include "composi/reactive/drain.hpp"
#include "composi/reactive/state.hpp"

#include "support/recording_applier.hpp"

#include <gtest/gtest.h>

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using composi::drain;
using composi::effect;
using composi::EffectModifier;
using composi::Instance;
using composi::Node;
using composi::PlatformHandle;
using composi::reconcile;
using composi::State;
using composi::test_support::RecordingApplier;

namespace {

struct Leaf : Node {
    void apply(PlatformHandle) const override {}
};

// Build an EffectModifier over a leaf whose body is the CLEANUP-form descriptor's wrapped body
// (so running it stashes the returned cleanup onto the owning Scope — the path the fix adds).
std::shared_ptr<Node> cleanup_effect_over_leaf(std::function<std::function<void()>()> body) {
    auto e = std::make_shared<EffectModifier>(effect{std::move(body)}.body);
    e->inner = std::make_shared<Leaf>();
    return e;
}

} // namespace

// Cleanup runs cleanup(prev) before body(next) on a dep change, exactly once per setup, and once
// more at teardown — never skipped, never doubled.
TEST(EffectCleanup, CleanupPairsEachSetupBeforeRerunAndAtTeardown) {
    RecordingApplier ap;
    Instance root{0};
    State<int> n{0};
    std::vector<std::string> log;
    auto dep = n;

    reconcile(
       {cleanup_effect_over_leaf([&]() -> std::function<void()> {
           (void) *dep; // subscribe n
           log.push_back("body");
           return [&] {
               log.push_back("cleanup");
           };
       })},
       root,
       ap);
    // Mount: body ran once, cleanup stashed (NOT run yet).
    EXPECT_EQ(log, (std::vector<std::string>{"body"}));

    n = 1;
    drain(); // dep change: cleanup(prev) THEN body(next)
    EXPECT_EQ(log, (std::vector<std::string>{
                       "body",
                       "cleanup",
                       "body",
                   }));

    n = 2;
    drain(); // again
    EXPECT_EQ(log, (std::vector<std::string>{
                       "body",
                       "cleanup",
                       "body",
                       "cleanup",
                       "body",
                   }));

    reconcile(
       {},
       root,
       ap); // unmount: the stashed cleanup runs once
    EXPECT_EQ(log,
              (std::vector<std::string>{
                  "body",
                  "cleanup",
                  "body",
                  "cleanup",
                  "body",
                  "cleanup",
              }));
}

// A body that returns NO cleanup (today's form) is unchanged: it runs on mount + each dep change,
// and teardown is a no-op (nothing to clean).
TEST(EffectCleanup, NoCleanupOverloadUnchanged) {
    RecordingApplier ap;
    Instance root{0};
    State<int> n{0};
    int runs = 0;
    auto dep = n;

    auto e = std::make_shared<EffectModifier>(effect([&] { // void body -> no-cleanup constructor
                                                  (void) *dep;
                                                  ++runs;
                                              })
                                                 .body);
    e->inner = std::make_shared<Leaf>();

    reconcile(
       {e},
       root,
       ap);
    EXPECT_EQ(runs, 1);

    n = 1;
    drain();
    EXPECT_EQ(runs, 2);

    reconcile(
       {},
       root,
       ap); // teardown: no cleanup, no crash
    n = 2;
    drain();
    EXPECT_EQ(runs, 2); // gone — no dangling re-run
}

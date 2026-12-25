#include "composi/composition/component.hpp"
#include "composi/composition/composition.hpp"
#include "composi/composition/effect.hpp"
#include "composi/composition/instance.hpp"
#include "composi/composition/node.hpp"
#include "composi/composition/node_builder.hpp"
#include "composi/composition/reconcile.hpp"
#include "composi/reactive/drain.hpp"
#include "composi/reactive/state.hpp"

#include "support/recording_applier.hpp"
#include "support/widgets.hpp"

#include <gtest/gtest.h>

#include <memory>
#include <vector>

using composi::Component;
using composi::Composition;
using composi::drain;
using composi::effect;
using composi::EffectModifier;
using composi::Instance;
using composi::Node;
using composi::NodeBuilder;
using composi::PlatformHandle;
using composi::reconcile;
using composi::State;
using composi::test_support::RecordingApplier;
using composi::test_support::Window;

namespace {

struct Leaf : Node {
    void apply(PlatformHandle) const override {}
};

std::shared_ptr<Node> effect_over_leaf(std::function<void()> body) {
    auto e = std::make_shared<EffectModifier>(std::move(body));
    e->inner = std::make_shared<Leaf>();
    return e;
}

} // namespace

TEST(Sink, EffectRunsOnMount) {
    RecordingApplier ap;
    Instance root{0};
    int runs = 0;

    reconcile(
       {effect_over_leaf([&] {
           ++runs;
       })},
       root,
       ap);

    EXPECT_EQ(runs, 1);          // the sink scope ran once at mount
    EXPECT_EQ(ap.count('c'), 1); // node materialised
}

TEST(Sink, EffectRerunsOnDepChangeWithoutReconcile) {
    RecordingApplier ap;
    Instance root{0};
    State<int> n{0};
    int runs = 0;

    reconcile(
       {effect_over_leaf([&] {
           ++runs;
           (void) *n; // subscribe the sink to n
       })},
       root,
       ap);
    EXPECT_EQ(runs, 1);

    ap.clear();
    n = 1;
    drain();

    EXPECT_EQ(runs, 2);           // only the sink re-ran
    EXPECT_EQ(ap.ops.size(), 0u); // no create/update/destroy -> no node rebuild
}

TEST(Sink, IdleEffectDoesNotRerun) {
    RecordingApplier ap;
    Instance root{0};
    State<int> touched{0};
    State<int> untouched{0};
    int runs = 0;

    reconcile(
       {effect_over_leaf([&] {
           ++runs;
           (void) *touched;
       })},
       root,
       ap);
    EXPECT_EQ(runs, 1);

    untouched = 5; // the sink never read this -> not enqueued
    drain();
    EXPECT_EQ(runs, 1);
}

TEST(Sink, EffectTornDownOnUnmount) {
    RecordingApplier ap;
    Instance root{0};
    State<int> n{0};
    int runs = 0;

    reconcile(
       {effect_over_leaf([&] {
           ++runs;
           (void) *n;
       })},
       root,
       ap);
    n = 1;
    drain();
    EXPECT_EQ(runs, 2);

    reconcile(
       {},
       root,
       ap); // remove the node -> sink scope destroyed (unsubscribes)
    int const before = runs;

    n = 2; // no live sink subscribes n now
    drain();
    EXPECT_EQ(runs, before); // no re-run, no dangling subscription
}

// The definitive fine-grained property: a reactive write re-runs the sink only, leaving the
// owning component's structural scope (and thus the reconciler) untouched.
TEST(Sink, EffectRerunDoesNotRecomposeComponent) {
    RecordingApplier ap;
    State<int> n{0};
    int bodyRuns = 0;
    int effectRuns = 0;

    auto screen = Component([&] {
        ++bodyRuns;
        Window("main", {}) | effect([&] {
            ++effectRuns;
            (void) *n;
        });
    });
    NodeBuilder body([&] {
        screen();
    });
    Composition comp(body, ap);

    comp.mount();
    EXPECT_EQ(bodyRuns, 1);
    EXPECT_EQ(effectRuns, 1); // sink ran on mount
    EXPECT_EQ(ap.count('c'), 1);

    ap.clear();
    n = 1;
    drain();

    EXPECT_EQ(effectRuns, 2);     // sink re-ran fine-grained
    EXPECT_EQ(bodyRuns, 1);       // component body did NOT recompose
    EXPECT_EQ(ap.ops.size(), 0u); // no reconcile op -> no node rebuild
}

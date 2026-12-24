#include "compose/composition/component.hpp"
#include "compose/composition/composition.hpp"
#include "compose/composition/node_builder.hpp"
#include "compose/reactive/drain.hpp"
#include "compose/reactive/state.hpp"

#include "support/recording_applier.hpp"
#include "support/widgets.hpp"

#include <gtest/gtest.h>

#include <vector>

using compose::Component;
using compose::Composition;
using compose::drain;
using compose::NodeBuilder;
using compose::State;
using compose::test_support::RecordingApplier;
using compose::test_support::Width;
using compose::test_support::Window;

TEST(Composition, ReactiveUpdateReusesWindow) {
    RecordingApplier ap;
    State<int> width{800};
    NodeBuilder body([&] { Window("main", {}) | Width{*width}; });
    Composition comp(body, ap);

    comp.mount();
    EXPECT_EQ(ap.count('c'), 1); // initial mount creates the window

    ap.clear();
    width = 400;                 // state change
    drain();                     // recompose -> reconcile
    EXPECT_EQ(ap.count('u'), 1); // same window updated
    EXPECT_EQ(ap.count('c'), 0);
    EXPECT_EQ(ap.count('d'), 0);
}

TEST(Composition, StructuralCreateAndDestroy) {
    RecordingApplier ap;
    State<bool> show{false};
    NodeBuilder body([&] {
        Window("main", {});
        if (*show) {
            Window("inspector", {});
        }
    });
    Composition comp(body, ap);

    comp.mount();
    EXPECT_EQ(ap.count('c'), 1); // just "main"

    ap.clear();
    show = true; // inspector appears
    drain();
    EXPECT_EQ(ap.count('c'), 1); // inspector created
    EXPECT_EQ(ap.count('u'), 1); // main reused

    ap.clear();
    show = false; // inspector disappears
    drain();
    EXPECT_EQ(ap.count('d'), 1); // inspector destroyed
    EXPECT_EQ(ap.count('c'), 0);
}

TEST(Composition, NoChangeNoRecompose) {
    RecordingApplier ap;
    State<int> unrelated{0};
    NodeBuilder body([&] { Window("main", {}); });
    Composition comp(body, ap);

    comp.mount();
    ap.clear();
    unrelated = 1; // builder never read `unrelated` -> scope not subscribed
    drain();
    EXPECT_EQ(ap.ops.size(), 0u); // nothing recomposed
}

TEST(Composition, ComponentRegistersGroupingNoPlatformOp) {
    RecordingApplier ap;
    auto panel = Component([] {}); // empty body descends to nothing -> no platform op
    NodeBuilder body([&] { panel(); });
    Composition comp(body, ap);

    comp.mount();
    EXPECT_EQ(ap.count('c'), 0); // grouping node owns no platform object
    ASSERT_EQ(comp.root().children.size(), 1u);
    EXPECT_EQ(comp.root().children.at(0)->handle, nullptr);
}

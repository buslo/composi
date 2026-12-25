#include "composi/composition/component.hpp"
#include "composi/composition/composition.hpp"
#include "composi/composition/node_builder.hpp"
#include "composi/reactive/drain.hpp"
#include "composi/reactive/state.hpp"

#include "support/recording_applier.hpp"
#include "support/widgets.hpp"

#include <gtest/gtest.h>

#include <vector>

using composi::Component;
using composi::Composition;
using composi::drain;
using composi::NodeBuilder;
using composi::State;
using composi::test_support::RecordingApplier;
using composi::test_support::Width;
using composi::test_support::Window;

// A component's body runs as its own scope: the window it emits is materialised via descent.
TEST(Descent, ComponentBodyEmitsWindow) {
    RecordingApplier ap;
    auto screen = Component([] {
        Window("main", {});
    });
    NodeBuilder body([&] {
        screen();
    });
    Composition comp(body, ap);

    comp.mount();
    EXPECT_EQ(ap.count('c'), 1); // window created via the component's descent
}

// State read inside a component re-runs only that component's scope.
TEST(Descent, ComponentStateReactsViaOwnScope) {
    RecordingApplier ap;
    State<int> width{800};
    auto screen = Component([&] {
        Window("main", {}) | Width{*width};
    });
    NodeBuilder body([&] {
        screen();
    });
    Composition comp(body, ap);

    comp.mount();
    EXPECT_EQ(ap.count('c'), 1);

    ap.clear();
    width = 400;
    drain();
    EXPECT_EQ(ap.count('u'), 1); // the component recomposed and updated its window
    EXPECT_EQ(ap.count('c'), 0);
    EXPECT_EQ(ap.count('d'), 0);
}

// Two sibling components recompose independently: writing one's state runs only it.
TEST(Descent, SiblingComponentsAreIndependent) {
    RecordingApplier ap;
    State<int> a{0};
    State<int> b{0};
    int aRuns = 0;
    int bRuns = 0;
    auto compA = Component([&] {
        ++aRuns;
        (void) *a;
        Window("a", {});
    });
    auto compB = Component([&] {
        ++bRuns;
        (void) *b;
        Window("b", {});
    });
    NodeBuilder body([&] {
        compA();
        compB();
    });
    Composition comp(body, ap);

    comp.mount();
    EXPECT_EQ(aRuns, 1);
    EXPECT_EQ(bRuns, 1);

    a = 1;
    drain();
    EXPECT_EQ(aRuns, 2); // only A re-ran
    EXPECT_EQ(bRuns, 1);
}

// Removing a component destroys its nested window handle (recursive teardown).
TEST(Descent, RemovingComponentDestroysNestedWindow) {
    RecordingApplier ap;
    State<bool> show{true};
    auto inner = Component([] {
        Window("inner", {});
    });
    NodeBuilder body([&] {
        if (*show) {
            inner();
        }
    });
    Composition comp(body, ap);

    comp.mount();
    EXPECT_EQ(ap.count('c'), 1); // component descended -> inner window created

    ap.clear();
    show = false;
    drain();
    EXPECT_EQ(ap.count('d'), 1); // component removed -> nested window destroyed
}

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
using composi::Instance;
using composi::Node;
using composi::NodeBuilder;
using composi::PlatformHandle;
using composi::reconcile;
using composi::State;
using composi::test_support::Box;
using composi::test_support::RecordingApplier;
using composi::test_support::Width;
using composi::test_support::Window;

namespace {

// A container test node: its content is a fixed child list (stands in for a window's content).
struct Container : Node {
    std::vector<std::shared_ptr<Node>> kids;
    void apply(PlatformHandle) const override {}
    std::vector<std::shared_ptr<Node>> build_content() const override {
        return kids;
    }
};

struct Leaf : Node {
    void apply(PlatformHandle) const override {}
};

std::shared_ptr<Leaf> leaf() {
    return std::make_shared<Leaf>();
}

Instance root_instance() {
    return Instance{0};
}

} // namespace

TEST(Content, ChildrenCreatedUnderParentHandle) {
    RecordingApplier ap;
    Instance root = root_instance();
    auto c = std::make_shared<Container>();
    c->kids = {leaf(), leaf()};

    reconcile(
       {c},
       root,
       ap);

    ASSERT_EQ(ap.count('c'), 3); // container + 2 children
    PlatformHandle container = ap.ops.at(0).handle;
    EXPECT_EQ(ap.ops.at(0).parent, nullptr);   // top-level: no parent
    EXPECT_EQ(ap.ops.at(1).parent, container); // children attached under the container handle
    EXPECT_EQ(ap.ops.at(2).parent, container);
    ASSERT_EQ(root.children.size(), 1u);
    EXPECT_EQ(root.children.at(0)->children.size(), 2u); // content lives in the container instance
}

TEST(Content, UpdateReusesChildHandles) {
    RecordingApplier ap;
    Instance root = root_instance();
    auto c = std::make_shared<Container>();
    c->kids = {leaf()};
    reconcile(
       {c},
       root,
       ap);
    ASSERT_EQ(ap.count('c'), 2);

    ap.clear();
    auto c2 = std::make_shared<Container>(); // same type+position -> matched; content re-descends
    c2->kids = {leaf()};
    reconcile(
       {c2},
       root,
       ap);
    EXPECT_EQ(ap.count('c'), 0); // child handle reused
    EXPECT_EQ(ap.count('u'), 2); // container + child updated
    EXPECT_EQ(ap.count('d'), 0);
}

TEST(Content, RemovingContentDestroysChildren) {
    RecordingApplier ap;
    Instance root = root_instance();
    auto c = std::make_shared<Container>();
    c->kids = {leaf(), leaf()};
    reconcile(
       {c},
       root,
       ap);

    ap.clear();
    auto empty = std::make_shared<Container>(); // now builds no content
    reconcile(
       {empty},
       root,
       ap);
    EXPECT_EQ(ap.count('d'), 2); // both children torn down
}

TEST(Content, WindowDescendsIntoSurface) {
    RecordingApplier ap;
    Instance root = root_instance();
    NodeBuilder b([] {
        Window("game", [] {
            Box();
        });
    });

    reconcile(
       b.build(),
       root,
       ap);

    ASSERT_EQ(ap.count('c'), 2); // window + its content surface
    PlatformHandle window = ap.ops.at(0).handle;
    EXPECT_EQ(ap.ops.at(0).parent, nullptr); // top-level window
    EXPECT_EQ(ap.ops.at(1).parent, window);  // surface attached under the window
}

// Regression: a Window wrapped in modifiers (`Window | Width | ...`) must still descend its
// content. The outermost node is the modifier, not the Window, so build_content has to thread
// through the erased chain (NodeModifier forwards to inner). Before that, a window with ANY
// modifier silently rendered no content (the example's surface never materialised).
TEST(Content, WindowContentDescendsThroughModifiers) {
    RecordingApplier ap;
    Instance root = root_instance();
    NodeBuilder b([] {
        Window("g", [] {
            Box();
        }) | Width{800};
    });

    reconcile(
       b.build(),
       root,
       ap);

    ASSERT_EQ(ap.count('c'), 2); // window + content surface, despite the Width modifier
    PlatformHandle window = ap.ops.at(0).handle;
    EXPECT_EQ(ap.ops.at(1).parent, window); // surface still attaches under the window
}

// --- Reactive content over a real component tree -----------------------------

// STRUCTURAL reactivity of content: a State read while building a window's content subscribes the
// ENCLOSING component's scope (content is built inside that scope's run via descend_content).
// Flipping it recomposes the component, which re-descends content -> the surface is reconciled
// in/out. This is the path the existing static tests never exercised.
TEST(Content, StateDrivenChildIsReconciledInAndOut) {
    RecordingApplier ap;
    State<bool> show{true};

    auto screen = Component([&] {
        Window("game", [&] {
            if (*show) { // read happens during content.build(), inside the component scope's run
                Box();
            }
        });
    });
    NodeBuilder body([&] {
        screen();
    });
    Composition comp(body, ap);

    comp.mount();
    EXPECT_EQ(ap.count('c'), 2); // window + content surface

    ap.clear();
    show = false; // surface's existence depends on this -> component recomposes, content re-descends
    drain();
    EXPECT_EQ(ap.count('d'), 1); // the surface destroyed
    EXPECT_EQ(ap.count('c'), 0); // window kept (matched), not recreated

    ap.clear();
    show = true;
    drain();
    EXPECT_EQ(ap.count('c'), 1); // surface re-created under the same window
}

// Window content is its OWN reactive boundary (an implicit component scope): a State read only
// inside the content re-runs just the content, NOT the enclosing component. This is the
// implicit content -> component behavior.
TEST(Content, WindowContentIsItsOwnScope) {
    RecordingApplier ap;
    State<bool> show{true};
    int outerRuns = 0;
    int contentRuns = 0;

    auto screen = Component([&] {
        ++outerRuns;
        Window("w", [&] {
            ++contentRuns;
            if (*show) { // read inside CONTENT -> subscribes the content scope, not the outer component
                Box();
            }
        });
    });
    NodeBuilder body([&] {
        screen();
    });
    Composition comp(body, ap);

    comp.mount();
    EXPECT_EQ(outerRuns, 1);
    EXPECT_EQ(contentRuns, 1);
    EXPECT_EQ(ap.count('c'), 2); // window + surface

    ap.clear();
    show = false;
    drain();
    EXPECT_EQ(contentRuns, 2);   // content re-ran (it subscribed show)
    EXPECT_EQ(outerRuns, 1);     // enclosing component did NOT re-run
    EXPECT_EQ(ap.count('d'), 1); // surface destroyed
}

// EVERY child-bearing container is a reactive boundary: a State
// read inside the INNERMOST container's content re-runs just that content scope — none of the
// enclosing container scopes, none of the outer component. This pins the locality guarantee the
// threaded reconcile depends on (a small structural change must not recompose the world), across
// the full nesting chain Window > Surface > Layer2D > Box(content).
TEST(Content, ContainerContentScopesAreLocalBoundaries) {
    RecordingApplier ap;
    State<bool> show{true};
    int outer = 0, win = 0, surf = 0, layer = 0, entity = 0;

    auto screen = Component([&] {
        ++outer;
        Window("w", [&] {
            ++win;
            Box([&] {
                ++surf;
                Box([&] {
                    ++layer;
                    Box("ship", [&] {
                        ++entity;
                        if (*show) { // read at the DEEPEST content -> subscribes only the entity's content
                            Box("turret");
                        }
                    });
                });
            });
        });
    });
    NodeBuilder body([&] {
        screen();
    });
    Composition comp(body, ap);

    comp.mount();
    EXPECT_EQ(outer, 1);
    EXPECT_EQ(win, 1);
    EXPECT_EQ(surf, 1);
    EXPECT_EQ(layer, 1);
    EXPECT_EQ(entity, 1);
    EXPECT_EQ(ap.count('c'), 5); // window + surface + layer + ship + turret

    ap.clear();
    show = false;
    drain();
    EXPECT_EQ(entity, 2); // the owning content scope re-ran
    EXPECT_EQ(layer, 1);  // every enclosing container scope did NOT
    EXPECT_EQ(surf, 1);
    EXPECT_EQ(win, 1);
    EXPECT_EQ(outer, 1);
    EXPECT_EQ(ap.count('d'), 1); // turret destroyed, nothing else touched
    EXPECT_EQ(ap.count('c'), 0);
}

// Same boundary, one level up: a read in the LAYER's content re-runs the layer content only —
// the surface/window/outer scopes stay quiet, and the entity subtree reconciles in/out beneath it.
TEST(Content, NestedContentIsItsOwnScope) {
    RecordingApplier ap;
    State<bool> show{true};
    int surf = 0, layer = 0;

    auto screen = Component([&] {
        Window("w", [&] {
            Box([&] {
                ++surf;
                Box([&] {
                    ++layer;
                    if (*show) {
                        Box("beacon");
                    }
                });
            });
        });
    });
    NodeBuilder body([&] {
        screen();
    });
    Composition comp(body, ap);

    comp.mount();
    EXPECT_EQ(surf, 1);
    EXPECT_EQ(layer, 1);

    ap.clear();
    show = false;
    drain();
    EXPECT_EQ(layer, 2);         // layer content re-ran (it subscribed show)
    EXPECT_EQ(surf, 1);          // surface content did NOT
    EXPECT_EQ(ap.count('d'), 1); // beacon destroyed
}

// Handle threading: a handle-less grouping node (a Component) can sit between a parent that owns
// a platform handle and a child that needs one. The child must attach to the NEAREST real
// ancestor handle (the window), threaded THROUGH the component. (Same shape the entity system
// needs: Surface -> ship Component -> Entity2D.)
TEST(Content, ChildOfNestedComponentAttachesToNearestRealHandle) {
    RecordingApplier ap;
    Instance root = root_instance();
    Component Inner([] {
        Box();
    });
    NodeBuilder b([&] {
        Window("w", [&] {
            Inner();
        });
    });

    reconcile(
       b.build(),
       root,
       ap);

    ASSERT_EQ(ap.count('c'), 2); // window + surface; Inner is grouping -> no handle of its own
    PlatformHandle window = ap.ops.at(0).handle;
    EXPECT_EQ(ap.ops.at(1).parent, window); // surface attaches to the window, through the component
}

// FINE-GRAINED reactivity of a child: a child node inside content carries its own sink (here an
// effect) subscribed to a State. Writing that State re-runs only the child's sink — content is
// NOT rebuilt and the reconciler does not run.
TEST(Content, ChildSinkRerunsWithoutReconcilingContent) {
    RecordingApplier ap;
    State<int> n{0};
    int sinkRuns = 0;

    auto screen = Component([&] {
        Window("game", [&] {
            Box() | effect([&] {
                ++sinkRuns;
                (void) *n; // subscribes the child's sink scope, not the component/content
            });
        });
    });
    NodeBuilder body([&] {
        screen();
    });
    Composition comp(body, ap);

    comp.mount();
    EXPECT_EQ(sinkRuns, 1);      // child's sink applied once on mount
    EXPECT_EQ(ap.count('c'), 2); // window + surface

    ap.clear();
    n = 1;
    drain();
    EXPECT_EQ(sinkRuns, 2);      // child sink re-ran fine-grained
    EXPECT_TRUE(ap.ops.empty()); // no create/update/destroy -> content not rebuilt
}

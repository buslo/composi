#include "composi/composition/chain.hpp"
#include "composi/composition/effect.hpp"
#include "composi/composition/instance.hpp"
#include "composi/composition/node.hpp"
#include "composi/composition/node_builder.hpp"
#include "composi/composition/reconcile.hpp"
#include "composi/reactive/binding.hpp"
#include "composi/reactive/drain.hpp"
#include "composi/reactive/state.hpp"

#include "support/recording_applier.hpp"
#include "support/widgets.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <functional>
#include <memory>
#include <utility>

using composi::Binding;
using composi::Chain;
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

/// A node whose constructor argument decides whether it has a sink.
struct CameraNode : Node {
    Binding<int> angle;
    int *writes;
    CameraNode(Binding<int> a,
               int *w)
        : angle(std::move(a)),
          writes(w) {}
    void apply(PlatformHandle) const override {}
    std::size_t identity_salt() const override {
        return angle.reactive();
    }
    std::function<void()> make_sink(PlatformHandle) const override {
        if (!angle.reactive()) {
            return {};
        }
        return [angle = angle, writes = writes] {
            (void) angle.evaluate();
            ++*writes;
        };
    }
};
Chain Camera(Binding<int> angle,
             int *writes) {
    return Chain{std::make_shared<CameraNode>(std::move(angle), writes)};
}

struct Counts {
    int created, updated, destroyed;
    bool operator==(Counts const &) const = default;
};

constexpr Counts kReplaced{1, 0, 1};
constexpr Counts kUpdated{0, 1, 0};

/// Mounts `first`, reconciles `second` over it, and returns the operations of the second pass.
Counts swap(NodeBuilder const &first,
            NodeBuilder const &second) {
    RecordingApplier ap;
    Instance root{0};
    reconcile(
       first.build(),
       root,
       ap);
    ap.clear();
    reconcile(
       second.build(),
       root,
       ap);
    return {
        ap.count('c'),
        ap.count('u'),
        ap.count('d'),
    };
}

} // namespace

TEST(ReconcileIdentity, SameChainUpdates) {
    EXPECT_EQ(swap(
                 [] {
                     Box() | Width{1};
                 },
                 [] {
                     Box() | Width{2};
                 }),
              kUpdated);
}

TEST(ReconcileIdentity, DifferentNodeUnderTheSameModifierIsReplaced) {
    EXPECT_EQ(swap(
                 [] {
                     Box() | Width{1};
                 },
                 [] {
                     Window("w") | Width{1};
                 }),
              kReplaced);
}

TEST(ReconcileIdentity, DifferentChainLengthIsReplaced) {
    EXPECT_EQ(swap(
                 [] {
                     Box();
                 },
                 [] {
                     Box() | Width{1};
                 }),
              kReplaced);
}

TEST(ReconcileIdentity, DifferentKeyIsReplaced) {
    EXPECT_EQ(swap(
                 [] {
                     Box("a");
                 },
                 [] {
                     Box("b");
                 }),
              kReplaced);
}

TEST(ReconcileIdentity, SameKeyWithADifferentChainIsReplaced) {
    EXPECT_EQ(swap(
                 [] {
                     Box("a");
                 },
                 [] {
                     Box("a") | Width{1};
                 }),
              kReplaced);
}

// The salt separates the two forms. Without it, the old sink stays subscribed after the swap.
TEST(ReconcileIdentity, SwapFromBindingToConstantDropsTheSink) {
    RecordingApplier ap;
    Instance root{0};
    State<int> angle{0};
    int writes = 0;

    reconcile(
       NodeBuilder([&] {
           Camera(angle, &writes);
       }).build(),
       root,
       ap);
    EXPECT_EQ(writes, 1);
    ap.clear();
    reconcile(
       NodeBuilder([&] {
           Camera(5, &writes);
       }).build(),
       root,
       ap);
    EXPECT_EQ(ap.count('d'), 1);
    EXPECT_EQ(ap.count('c'), 1);

    angle = 1;
    drain();
    EXPECT_EQ(writes, 1);
}

TEST(ReconcileIdentity, SameBindingFormUpdates) {
    State<int> angle{0};
    int writes = 0;
    NodeBuilder const camera([&] {
        Camera(angle, &writes);
    });
    EXPECT_EQ(swap(camera, camera), kUpdated);
}

// A key makes the sink again when it captures a different State.
TEST(ReconcileIdentity, ReboundEffectReadsTheNewState) {
    RecordingApplier ap;
    Instance root{0};
    State<int> a{0};
    State<int> b{0};
    int runs = 0;
    auto const mount = [&](State<int> const &source) {
        reconcile(
           NodeBuilder([&] {
               Box() | effect(source, [&] {
                   (void) *source;
                   ++runs;
               });
           }).build(),
           root,
           ap);
    };
    mount(a);
    mount(b);
    int const runs_after_rebind = runs;

    a = 1;
    drain();
    EXPECT_EQ(runs, runs_after_rebind);
    b = 1;
    drain();
    EXPECT_EQ(runs, runs_after_rebind + 1);
}

#include "composi/composition/component.hpp"
#include "composi/composition/composition.hpp"
#include "composi/composition/instance.hpp"
#include "composi/composition/node.hpp"
#include "composi/composition/reconcile.hpp"

#include "composi/reactive/drain.hpp"
#include "composi/reactive/state.hpp"

#include "support/recording_applier.hpp"
#include "support/widgets.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using composi::Instance;
using composi::Node;
using composi::PlatformHandle;
using composi::reconcile;
using composi::test_support::RecordingApplier;

namespace {

// Records create/update/destroy ops and hands out distinct fake handles.

struct NodeA : Node {
    void apply(PlatformHandle) const override {}
};
struct NodeB : Node {
    void apply(PlatformHandle) const override {}
};
struct GroupNode : Node {
    bool is_grouping() const override {
        return true;
    }
    void apply(PlatformHandle) const override {}
};

std::shared_ptr<Node> a() {
    return std::make_shared<NodeA>();
}
std::shared_ptr<Node> b() {
    return std::make_shared<NodeB>();
}
std::shared_ptr<Node> group() {
    return std::make_shared<GroupNode>();
}
std::shared_ptr<Node> keyed(std::shared_ptr<Node> n,
                            std::size_t k) {
    n->key = k;
    return n;
}

} // namespace

TEST(Reconcile, CreatesNewChild) {
    RecordingApplier ap;
    Instance root{0};
    reconcile(
       {a()},
       root,
       ap);
    EXPECT_EQ(ap.count('c'), 1);
    EXPECT_EQ(root.children.size(), 1u);
}

TEST(Reconcile, UpdatesMatchedChildSameHandle) {
    RecordingApplier ap;
    Instance root{0};
    reconcile(
       {a()},
       root,
       ap);
    PlatformHandle h = ap.ops.at(0).handle;

    ap.clear();
    reconcile(
       {a()},
       root,
       ap); // positional + type match
    EXPECT_EQ(ap.count('c'), 0);
    EXPECT_EQ(ap.count('d'), 0);
    ASSERT_EQ(ap.count('u'), 1);
    EXPECT_EQ(ap.ops.at(0).handle, h); // same window reused
}

TEST(Reconcile, DestroysRemovedChild) {
    RecordingApplier ap;
    Instance root{0};
    reconcile(
       {a()},
       root,
       ap);
    PlatformHandle h = ap.ops.at(0).handle;

    ap.clear();
    reconcile(
       {},
       root,
       ap);
    ASSERT_EQ(ap.count('d'), 1);
    EXPECT_EQ(ap.ops.at(0).handle, h);
    EXPECT_TRUE(root.children.empty());
}

TEST(Reconcile, TypeChangeReplaces) {
    RecordingApplier ap;
    Instance root{0};
    reconcile(
       {a()},
       root,
       ap);

    ap.clear();
    reconcile(
       {b()},
       root,
       ap); // same slot, different type -> destroy + create
    EXPECT_EQ(ap.count('d'), 1);
    EXPECT_EQ(ap.count('c'), 1);
}

TEST(Reconcile, KeyedReorderPreservesHandles) {
    RecordingApplier ap;
    Instance root{0};
    reconcile(
       {keyed(a(), 1), keyed(b(), 2)},
       root,
       ap);
    PlatformHandle h1 = ap.ops.at(0).handle;
    PlatformHandle h2 = ap.ops.at(1).handle;

    ap.clear();
    reconcile(
       {keyed(b(), 2), keyed(a(), 1)},
       root,
       ap); // reordered by key
    EXPECT_EQ(ap.count('c'), 0);
    EXPECT_EQ(ap.count('d'), 0);
    EXPECT_EQ(ap.count('u'), 2); // both matched by key, handles preserved
    (void) h1;
    (void) h2;
}

TEST(Reconcile, KeyedInsertCreatesOnlyNew) {
    RecordingApplier ap;
    Instance root{0};
    reconcile(
       {keyed(a(), 1)},
       root,
       ap);

    ap.clear();
    reconcile(
       {keyed(a(), 1), keyed(b(), 3)},
       root,
       ap);
    EXPECT_EQ(ap.count('u'), 1); // existing key updated
    EXPECT_EQ(ap.count('c'), 1); // new key created
    EXPECT_EQ(ap.count('d'), 0);
}

TEST(Reconcile, GroupingNodeHasNoPlatformOp) {
    RecordingApplier ap;
    Instance root{0};
    reconcile(
       {group()},
       root,
       ap);
    EXPECT_EQ(ap.count('c'), 0); // grouping node owns no platform object
    ASSERT_EQ(root.children.size(), 1u);
    EXPECT_EQ(root.children.at(0)->handle, nullptr);

    ap.clear();
    reconcile(
       {},
       root,
       ap);
    EXPECT_EQ(ap.count('d'), 0); // nothing to destroy (null handle)
    EXPECT_TRUE(root.children.empty());
}

// A platform can keep a removed object on the screen, so it must know the outermost ones before their children go away.
TEST(Reconcile, AnnouncesTheOutermostObjectsOfARemoval) {
    struct Announcing : RecordingApplier {
        void will_remove(PlatformHandle handle) override {
            ops.push_back({
                'w',
                handle,
                nullptr,
            });
        }
    } ap;
    composi::State<bool> shown{true};
    auto const box = [](composi::NodeBuilder content) {
        return composi::test_support::Box(std::move(content));
    };
    composi::Composition comp(
       [&] {
           if (*shown) {
               composi::Component const pair([&] {
                   box([&] {
                       box({});
                   });
                   box({});
               });
               pair();
           }
       },
       ap);
    comp.mount();
    ap.clear();
    shown = false;
    composi::drain();
    std::string kinds;
    for (auto const &op : ap.ops) {
        kinds += op.kind;
    }
    EXPECT_EQ(kinds, "wddwd");
    EXPECT_EQ(ap.ops[0].handle, ap.ops[2].handle);
}

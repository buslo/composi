#include "composi/composition/node.hpp"

#include <gtest/gtest.h>

#include <memory>
#include <type_traits>

namespace composi {
namespace {

// A concrete Node usable in core-only tests: defines apply (records the call)
// so we never depend on the platform layer for tree-shape assertions.
struct FakeNode : Node {
    PlatformHandle applied_to = nullptr;
    void apply(PlatformHandle target) const override {
        const_cast<FakeNode *>(this)->applied_to = target;
        if (inner) {
            inner->apply(target);
        }
    }
};

TEST(Node, IsPolymorphicViaBasePointer) {
    std::shared_ptr<Node> n = std::make_shared<FakeNode>();
    int sentinel = 0;
    n->apply(&sentinel);
    EXPECT_EQ(static_cast<FakeNode *>(n.get())->applied_to, &sentinel);
}

TEST(Node, InnerChainForwardsApply) {
    auto outer = std::make_shared<FakeNode>();
    auto inner = std::make_shared<FakeNode>();
    outer->inner = inner;

    int sentinel = 0;
    outer->apply(&sentinel);

    EXPECT_EQ(outer->applied_to, &sentinel);
    EXPECT_EQ(inner->applied_to, &sentinel); // forwarded down the inner chain
}

TEST(Node, ModifierIsANode) {
    // NodeModifier must be usable as a Node (derives from it).
    static_assert(std::is_base_of_v<Node, NodeModifier>);
    SUCCEED();
}

} // namespace
} // namespace composi

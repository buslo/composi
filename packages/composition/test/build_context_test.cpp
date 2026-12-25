#include "composi/composition/build_context.hpp"
#include "composi/composition/node.hpp"

#include <gtest/gtest.h>

#include <memory>

namespace composi {
namespace {

struct StubNode : Node {
    void apply(PlatformHandle) const override {}
};

TEST(BuildContext, NoCurrentByDefault) {
    EXPECT_EQ(BuildContext::current(), nullptr);
}

TEST(BuildContext, ScopeSetsAndRestoresCurrent) {
    EXPECT_EQ(BuildContext::current(), nullptr);
    BuildContext ctx;
    {
        BuildScope scope(ctx);
        EXPECT_EQ(BuildContext::current(), &ctx);
    }
    EXPECT_EQ(BuildContext::current(), nullptr); // restored on scope exit
}

TEST(BuildContext, NestedScopesRestorePrevious) {
    BuildContext outer;
    BuildContext inner;
    BuildScope outerScope(outer);
    EXPECT_EQ(BuildContext::current(), &outer);
    {
        BuildScope innerScope(inner);
        EXPECT_EQ(BuildContext::current(), &inner);
    }
    EXPECT_EQ(BuildContext::current(), &outer); // previous, not null
}

TEST(BuildContext, AddThenTakeReturnsNodesInOrder) {
    BuildContext ctx;
    auto a = std::make_shared<StubNode>();
    auto b = std::make_shared<StubNode>();
    ctx.add(a);
    ctx.add(b);

    auto nodes = ctx.take();
    ASSERT_EQ(nodes.size(), 2u);
    EXPECT_EQ(nodes[0], a);
    EXPECT_EQ(nodes[1], b);
}

TEST(BuildContext, TakeEmptiesContext) {
    BuildContext ctx;
    ctx.add(std::make_shared<StubNode>());
    (void) ctx.take();
    EXPECT_TRUE(ctx.take().empty()); // second take yields nothing
}

} // namespace
} // namespace composi

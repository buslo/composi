#include "composi/reactive/topo_sort.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <vector>

namespace composi {
namespace {

// Index of `node` within `order`, or -1 if absent.
int position(std::vector<int> const &order,
             int node) {
    auto it = std::find(
       order.begin(),
       order.end(),
       node);
    return it == order.end() ? -1 : static_cast<int>(it - order.begin());
}

TEST(TopoSort, LinearChainRunsProducersFirst) {
    // 0 -> 1 -> 2
    auto r = topo_sort(3, {{0, 1}, {1, 2}});

    EXPECT_FALSE(r.has_cycle);
    ASSERT_EQ(r.order.size(), 3u);
    EXPECT_LT(position(r.order, 0), position(r.order, 1));
    EXPECT_LT(position(r.order, 1), position(r.order, 2));
    ASSERT_EQ(r.groups.size(), 1u); // all connected -> one component
}

TEST(TopoSort, DiamondOrdersSourceFirstSinkLast) {
    // 0 -> 1, 0 -> 2, 1 -> 3, 2 -> 3
    auto r = topo_sort(
       4,
       {
           {0, 1},
           {0, 2},
           {1, 3},
           {2, 3},
       });

    EXPECT_FALSE(r.has_cycle);
    EXPECT_LT(position(r.order, 0), position(r.order, 1));
    EXPECT_LT(position(r.order, 0), position(r.order, 2));
    EXPECT_LT(position(r.order, 1), position(r.order, 3));
    EXPECT_LT(position(r.order, 2), position(r.order, 3));
    ASSERT_EQ(r.groups.size(), 1u);
}

TEST(TopoSort, DisjointSubgraphsAreSeparateGroups) {
    // 0 -> 1   and   2 -> 3  (no edge between)
    auto r = topo_sort(4, {{0, 1}, {2, 3}});

    EXPECT_FALSE(r.has_cycle);
    ASSERT_EQ(r.groups.size(), 2u); // two independent components
    // each group sorted for a stable membership check
    for (auto &g : r.groups) {
        std::sort(g.begin(), g.end());
    }
    std::sort(r.groups.begin(), r.groups.end());
    EXPECT_EQ(r.groups[0], (std::vector<int>{0, 1}));
    EXPECT_EQ(r.groups[1], (std::vector<int>{2, 3}));
}

TEST(TopoSort, IsolatedNodesAreSingletonGroups) {
    auto r = topo_sort(3, {}); // no edges

    EXPECT_FALSE(r.has_cycle);
    EXPECT_EQ(r.order.size(), 3u);
    EXPECT_EQ(r.groups.size(), 3u); // three singletons
}

TEST(TopoSort, CycleIsDetected) {
    // 0 -> 1 -> 0
    auto r = topo_sort(2, {{0, 1}, {1, 0}});

    EXPECT_TRUE(r.has_cycle);
}

TEST(TopoSort, SelfLoopIsCycle) {
    auto r = topo_sort(1, {{0, 0}});
    EXPECT_TRUE(r.has_cycle);
}

} // namespace
} // namespace composi

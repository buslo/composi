#include "composi/composition/chain.hpp"
#include "composi/composition/effect.hpp"
#include "composi/composition/node_builder.hpp"

#include "support/widgets.hpp"

#include <gtest/gtest.h>

using composi::effect;
using composi::EffectModifier;
using composi::NodeBuilder;
using composi::test_support::Box;
using composi::test_support::Width;
using composi::test_support::WidthModifier;
using composi::test_support::Window;
using composi::test_support::WindowNode;

TEST(Chain, RegistersOnceAndNestsOuterToInner) {
    NodeBuilder builder([] {
        Window("main")
           | Width{800}
           | effect([] {});
    });
    auto nodes = builder.build();

    ASSERT_EQ(nodes.size(), 1u);
    ASSERT_NE(dynamic_cast<EffectModifier *>(nodes[0].get()), nullptr);
    auto *width = dynamic_cast<WidthModifier *>(nodes[0]->inner.get());
    ASSERT_NE(width, nullptr);
    EXPECT_EQ(width->width, 800);
    auto *window = dynamic_cast<WindowNode *>(width->inner.get());
    ASSERT_NE(window, nullptr);
    EXPECT_EQ(window->title, "main");
}

TEST(Chain, OneModifierValueAppliesToTwoNodes) {
    Width const wide{1024};
    NodeBuilder builder([&] {
        Window("a") | wide;
        Window("b") | wide;
    });
    auto nodes = builder.build();

    ASSERT_EQ(nodes.size(), 2u);
    EXPECT_NE(nodes[0], nodes[1]);
    EXPECT_EQ(dynamic_cast<WindowNode &>(*nodes[0]->inner).title, "a");
    EXPECT_EQ(dynamic_cast<WindowNode &>(*nodes[1]->inner).title, "b");
}

TEST(Chain, ModifierTakesTheKeyOfTheNode) {
    auto nodes = NodeBuilder([] {
                     Box("ship")
                        | Width{1}
                        | effect([] {});
                 }).build();

    ASSERT_EQ(nodes.size(), 1u);
    ASSERT_TRUE(nodes[0]->key.has_value());
    EXPECT_EQ(nodes[0]->key, nodes[0]->inner->inner->key);
}

TEST(Chain, OutsideABuilderTheNodeIsDropped) {
    Window("nobody collects this") | Width{1};
}

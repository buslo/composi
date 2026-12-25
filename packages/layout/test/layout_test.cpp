// The frames that each container and each modifier gives, with simple leaves in the place of platform views.
#include "composi/layout/containers.hpp"
#include "composi/layout/element.hpp"
#include "composi/layout/modifiers.hpp"
#include "composi/layout/node.hpp"
#include "composi/layout/tree.hpp"

#include "composi/composition/component.hpp"
#include "composi/composition/composition.hpp"
#include "composi/composition/effect.hpp"
#include "composi/reactive/drain.hpp"
#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

namespace composi::layout {

void PrintTo(Rect const &r,
             std::ostream *out) {
    *out << "{" << r.origin.x << ", " << r.origin.y << ", " << r.size.width << " x " << r.size.height << "}";
}

namespace {

/// Characters of 10 x 20 that wrap at the offered width, as a text does.
class TextElement : public Element {
public:
    std::string name;
    int length = 0;
    int measured = 0;

protected:
    Size pick_size(Proposal proposal) override {
        ++measured;
        double const ideal = length * 10.0;
        double const width = std::clamp(
           proposal.width.value_or(ideal),
           10.0,
           ideal);
        double const columns = std::floor(width / 10);
        return {columns * 10, std::ceil(length / columns) * 20};
    }
};
struct TextNode : LayoutNode {
    std::string name;
    int length;
    TextNode(std::string n,
             int l)
        : name(std::move(n)),
          length(l) {}
    std::unique_ptr<Element> make_element() const override {
        return std::make_unique<TextElement>();
    }
    void update(Element &element) const override {
        static_cast<TextElement &>(element).name = name;
        static_cast<TextElement &>(element).length = length;
    }
};
Chain Text(std::string name,
           int length) {
    return Chain{std::make_shared<TextNode>(std::move(name), length)};
}

/// Fills the offered space.
class FillElement : public TextElement {
protected:
    Size pick_size(Proposal proposal) override {
        return {proposal.width.value_or(10), proposal.height.value_or(10)};
    }
};
struct FillNode : TextNode {
    using TextNode::TextNode;
    std::unique_ptr<Element> make_element() const override {
        return std::make_unique<FillElement>();
    }
};
Chain Fill(std::string name) {
    return Chain{std::make_shared<FillNode>(std::move(name), 0)};
}

void collect(Element const &element,
             Point origin,
             std::vector<std::pair<std::string, Rect>> &found) {
    for (Element const *child : element.children()) {
        Point const place{origin.x + child->frame().origin.x, origin.y + child->frame().origin.y};
        if (auto const *text = dynamic_cast<TextElement const *>(child)) {
            found.emplace_back(text->name, Rect{place, child->frame().size});
        }
        collect(
           *child,
           place,
           found);
    }
}

/// The leaves with their place in the window, in paint order.
std::vector<std::pair<std::string, Rect>> leaves(Tree &tree,
                                                 Size window) {
    tree.layout(window);
    std::vector<std::pair<std::string, Rect>> found;
    collect(
       tree.root(),
       {},
       found);
    return found;
}

std::map<std::string, Rect> frames(NodeBuilder content,
                                   Size window = {100, 100}) {
    Tree tree;
    Composition composition(std::move(content), tree);
    composition.mount();
    auto const found = leaves(tree, window);
    return {found.begin(), found.end()};
}

using Frames = std::map<std::string, Rect>;
constexpr Alignment kTopLeft{Align::Start, Align::Start};
constexpr Frame kWindow{
    .width = kInfinity,
    .height = kInfinity,
    .align = kTopLeft,
};

} // namespace

TEST(Row, PlacesChildrenWithSpacingAndAlignment) {
    EXPECT_EQ(frames([] {
                  Row(
                     {
                         .spacing = 5,
                         .align = Align::End,
                     },
                     [] {
                         Text("a", 1);
                         Text("b", 2) | Frame{.height = 40};
                     })
                     | kWindow;
              }),
              (Frames{
                  {"a", {{0, 20}, {10, 20}}},
                  {"b", {{15, 10}, {20, 20}}},
              }));
}

TEST(Column, PlacesChildrenBelowEachOtherInTheCenter) {
    EXPECT_EQ(frames([] {
                  Column([] {
                      Text("a", 4);
                      Text("b", 2);
                  }) | kWindow;
              }),
              (Frames{
                  {"a", {{0, 0}, {40, 20}}},
                  {"b", {{10, 20}, {20, 20}}},
              }));
}

TEST(Row, FlexibleChildrenShareTheRest) {
    EXPECT_EQ(frames([] {
                  Row([] {
                      Fill("left");
                      Text("a", 2);
                      Fill("right");
                  });
              }),
              (Frames{
                  {"left", {{0, 0}, {40, 100}}},
                  {"a", {{40, 40}, {20, 20}}},
                  {"right", {{60, 0}, {40, 100}}},
              }));
}

TEST(Row, ASpacerTakesOnlyWhatTheTextLeaves) {
    EXPECT_EQ(frames([] {
                  Row([] {
                      Text("a", 7); // wider than half of the row, and it must not wrap
                      Spacer();
                      Text("b", 1);
                  }) | Frame{.align = kTopLeft};
              }),
              (Frames{
                  {"a", {{0, 40}, {70, 20}}},
                  {"b", {{90, 40}, {10, 20}}},
              }));
}

TEST(Row, ALongTextWrapsNextToAShortOne) {
    EXPECT_EQ(frames([] {
                  Row({.align = Align::Start}, [] {
                      Text("short", 2);
                      Text("long", 12);
                  }) | kWindow;
              }),
              (Frames{
                  {"short", {{0, 0}, {20, 20}}},
                  {"long", {{20, 0}, {80, 40}}},
              }));
}

TEST(Box, PutsChildrenOnTopOfEachOther) {
    EXPECT_EQ(frames([] {
                  Box({Align::End, Align::Start}, [] {
                      Text("back", 6) | Frame{.height = 60};
                      Text("front", 2);
                  }) | kWindow;
              }),
              (Frames{
                  {"back", {{0, 20}, {60, 20}}},
                  {"front", {{40, 0}, {20, 20}}},
              }));
}

TEST(Modifiers, TheOrderOfPaddingAndBackgroundMatters) {
    auto const fill = [] {
        Fill("fill");
    };
    EXPECT_EQ(frames([=] {
                  Text("a", 2)
                     | Padding{8}
                     | Background{fill}
                     | kWindow;
              }),
              (Frames{
                  {"a", {{8, 8}, {20, 20}}},
                  {"fill", {{0, 0}, {36, 36}}},
              }));
    EXPECT_EQ(frames([=] {
                  Text("a", 2)
                     | Background{fill}
                     | Padding{8}
                     | kWindow;
              }),
              (Frames{
                  {"a", {{8, 8}, {20, 20}}},
                  {"fill", {{8, 8}, {20, 20}}},
              }));
}

TEST(Modifiers, PaddingAdds) {
    EXPECT_EQ(frames([] {
                  Text("a", 1)
                     | Padding{4}
                     | Padding{1, 2, 3, 4}
                     | kWindow;
              }),
              (Frames{
                  {"a", {{5, 6}, {10, 20}}},
              }));
}

TEST(Frame, AMaximumKeepsAShortContentAndWrapsALongOne) {
    EXPECT_EQ(frames([] {
                  Text("a", 2)
                     | Frame{.max_width = 50}
                     | kWindow;
              }),
              (Frames{
                  {"a", {{0, 0}, {20, 20}}},
              }));
    EXPECT_EQ(frames([] {
                  Text("a", 8)
                     | Frame{.max_width = 50}
                     | kWindow;
              }),
              (Frames{
                  {"a", {{0, 0}, {50, 40}}},
              }));
}

TEST(Frame, AMinimumGivesMoreSpaceThanTheContent) {
    auto const fill = [] {
        Fill("fill");
    };
    EXPECT_EQ(frames([=] {
                  Text(
                     "a",
                     2)
                     | Frame{
                         .min_width = 60,
                         .min_height = 40,
                     }
                     | Background{fill}
                     | kWindow;
              }),
              (Frames{
                  {"a", {{20, 10}, {20, 20}}},
                  {"fill", {{0, 0}, {60, 40}}},
              }));
    EXPECT_EQ(frames([=] {
                  Text("a", 8)
                     | Frame{.min_width = 60}
                     | Background{fill}
                     | kWindow;
              }),
              (Frames{
                  {"a", {{0, 0}, {80, 20}}},
                  {"fill", {{0, 0}, {80, 20}}},
              }));
}

TEST(Frame, TheLimitsApplyToAContentThatFills) {
    EXPECT_EQ(frames([] {
                  Fill("a")
                     | Frame{
                         .min_height = 150,
                         .max_width = 50,
                     }
                     | kWindow;
              }),
              (Frames{
                  {"a", {{0, 0}, {50, 150}}},
              }));
    // Below the maximum, the offered space decides.
    EXPECT_EQ(frames([] {
                  Fill("a")
                     | Frame{.max_width = 500}
                     | kWindow;
              }),
              (Frames{
                  {"a", {{0, 0}, {100, 100}}},
              }));
}

TEST(Frame, TheLimitsApplyToItsOwnSize) {
    auto const fill = [] {
        Fill("fill");
    };
    EXPECT_EQ(frames([=] {
                  Text(
                     "a",
                     2)
                     | Frame{
                         .width = kInfinity,
                         .max_width = 60,
                     }
                     | Background{fill}
                     | kWindow;
              }),
              (Frames{
                  {"a", {{20, 0}, {20, 20}}},
                  {"fill", {{0, 0}, {60, 20}}},
              }));
    EXPECT_EQ(frames([=] {
                  Text(
                     "a",
                     2)
                     | Frame{
                         .width = 10,
                         .min_width = 40,
                         .max_width = 30,
                     }
                     | Background{fill}
                     | kWindow;
              }),
              (Frames{
                  {"a", {{10, 0}, {20, 20}}},
                  {"fill", {{0, 0}, {40, 20}}},
              }));
}

TEST(Frame, AStackGivesTheRestOfALimitedChildToTheOthers) {
    EXPECT_EQ(frames([] {
                  Row([] {
                      Fill("a") | Frame{.max_width = 20};
                      Fill("b");
                      Fill("c") | Frame{.min_width = 60};
                  });
              }),
              (Frames{
                  {"a", {{0, 0}, {20, 100}}},
                  {"b", {{20, 0}, {20, 100}}},
                  {"c", {{40, 0}, {60, 100}}},
              }));
}

TEST(Frame, ATextLeavesTheMinimumOfTheNextChild) {
    EXPECT_EQ(frames([] {
                  Row([] {
                      Text("a", 10);
                      Fill("b") | Frame{.min_width = 80};
                  }) | kWindow;
              }),
              (Frames{
                  {"a", {{0, 0}, {20, 100}}},
                  {"b", {{20, 0}, {80, 100}}},
              }));
}

// A scroll view offers no height, and a row in it offers no width.
TEST(Frame, TheLimitsApplyToTheIdealSize) {
    Tree tree;
    Composition composition(
       [] {
           Text("a", 8) | Frame{.max_width = 50};
           Fill("b") | Frame{.min_height = 30};
       },
       tree);
    composition.mount();
    auto const ideal = [&](std::size_t child) {
        return tree.root().children()[child]->measure({});
    };
    EXPECT_EQ(ideal(0), (Size{50, 40}));
    EXPECT_EQ(ideal(1), (Size{10, 30}));
}

TEST(Modifiers, AnOverlayDoesNotChangeTheSize) {
    EXPECT_EQ(frames([] {
                  Row([] {
                      Text("a", 3) | Overlay{{Align::End, Align::Start}, [] {
                                                 Text("badge", 1);
                                             }};
                      Text("b", 1);
                  }) | kWindow;
              }),
              (Frames{
                  {"a", {{0, 0}, {30, 20}}},
                  {"badge", {{20, 0}, {10, 20}}},
                  {"b", {{30, 0}, {10, 20}}},
              }));
}

TEST(Modifiers, PaintOrderIsBackgroundContentOverlay) {
    Tree tree;
    Composition composition(
       [] {
           Text("content", 1)
              | Overlay{[] {
                    Text("front", 1);
                }}
              | Background{[] {
                    Text("back", 1);
                }};
       },
       tree);
    composition.mount();
    std::vector<std::string> names;
    for (auto const &[name, frame] : leaves(tree, {100, 100})) {
        names.push_back(name);
    }
    EXPECT_EQ(names, (std::vector<std::string>{
                         "back",
                         "content",
                         "front",
                     }));
}

TEST(Modifiers, AnEffectCanFollowALayoutModifier) {
    int runs = 0;
    auto const found = frames([&] {
        Text("a", 1)
           | Padding{2}
           | effect([&] {
                 ++runs;
             })
           | kWindow;
    });
    EXPECT_EQ(runs, 1);
    EXPECT_EQ(found.at("a"), (Rect{{2, 2}, {10, 20}}));
}

// The decoration can declare no element, or several. The content must stay the content.
TEST(Modifiers, ADecorationCanChangeItsNumberOfChildren) {
    Tree tree;
    State count{0};
    Composition composition(
       [=] {
           Text("a", 2)
              | Background{[=] {
                    for (int i = 0; i < *count; ++i) {
                        Fill("fill " + std::to_string(i));
                    }
                }}
              | kWindow;
       },
       tree);
    composition.mount();
    Rect const frame{{0, 0}, {20, 20}};
    using Leaves = std::vector<std::pair<std::string, Rect>>;
    EXPECT_EQ(leaves(tree, {100, 100}), (Leaves{
                                            {"a", frame},
                                        }));
    count = 2;
    drain();
    EXPECT_EQ(
       leaves(tree, {100, 100}),
       (Leaves{
           {"fill 0", frame},
           {"fill 1", frame},
           {"a", frame},
       }));
}

TEST(Tree, AStateChangeMovesTheSiblings) {
    Tree tree;
    State length{1};
    Component const label([=] {
        Text("a", *length);
    });
    Composition composition(
       [=] {
           Row([=] {
               label();
               Text("b", 1);
           }) | kWindow;
       },
       tree);
    composition.mount();
    EXPECT_EQ(leaves(tree, {100, 100})[1].second.origin.x, 10);
    length = 5;
    drain();
    EXPECT_EQ(leaves(tree, {100, 100})[1].second.origin.x, 50);
}

TEST(Tree, DeepStacksDoNotMeasureALeafTooOften) {
    Tree tree;
    Composition composition(
       [] {
           // Ten levels. Without the cache, the leaf measures about 3^10 = 59049 times.
           Row([] {
               Column([] {
                   Row([] {
                       Column([] {
                           Row([] {
                               Column([] {
                                   Row([] {
                                       Column([] {
                                           Row([] {
                                               Column([] {
                                                   Text("a", 3);
                                               });
                                           });
                                       });
                                   });
                               });
                           });
                       });
                   });
               });
           });
       },
       tree);
    composition.mount();
    tree.layout({100, 100});
    Element const *leaf = &tree.root();
    while (!leaf->children().empty()) {
        leaf = leaf->children()[0];
    }
    EXPECT_LT(dynamic_cast<TextElement const &>(*leaf).measured, 20);
}

} // namespace composi::layout

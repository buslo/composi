#include "composi/layout/containers.hpp"

#include "box_element.hpp"

#include "composi/layout/element.hpp"
#include "composi/layout/node.hpp"

#include "composi/composition/component.hpp"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace composi::layout {

Size BoxElement::pick_size(Proposal proposal) {
    Size size;
    for (Element *child : children()) {
        Size const picked = child->measure(proposal);
        size = {std::max(size.width, picked.width), std::max(size.height, picked.height)};
    }
    return size;
}

void BoxElement::place_children(Proposal proposal,
                                Size size) {
    for (Element *child : children()) {
        child->place(align.place(size, child->measure(proposal)), proposal);
    }
}

namespace {

/// The code of a stack works along its direction (`main`) and across it (`cross`), for both axes.
class StackElement : public Element {
public:
    explicit StackElement(Axis axis)
        : axis_(axis) {}

    Stack options;

protected:
    Size pick_size(Proposal proposal) override {
        double main = gaps();
        double cross = 0;
        for (Item const &item : offer(proposal)) {
            main += item.main;
            cross = std::max(cross, item.cross);
        }
        return make<Size>(main, cross);
    }

    void place_children(Proposal proposal,
                        Size size) override {
        double const space = axis_ == Axis::Horizontal ? size.height : size.width;
        double main = 0;
        for (Item const &item : offer(proposal)) {
            item.child->place(
               make<Point>(main, aligned(
                                    options.align,
                                    space,
                                    item.cross)),
               item.proposal);
            main += item.main + options.spacing;
        }
    }

private:
    struct Item {
        Element *child;
        Proposal proposal = {};
        double main = 0;
        double cross = 0;
    };

    template <class T>
    T make(auto main,
           auto cross) const {
        return axis_ == Axis::Horizontal ? T{main, cross} : T{cross, main};
    }

    double gaps() const {
        return children().empty() ? 0 : options.spacing * static_cast<double>(children().size() - 1);
    }

    void measure(Item &item,
                 std::optional<double> main,
                 std::optional<double> cross) const {
        item.proposal = make<Proposal>(main, cross);
        Size const size = item.child->measure(item.proposal);
        item.main = axis_ == Axis::Horizontal ? size.width : size.height;
        item.cross = axis_ == Axis::Horizontal ? size.height : size.width;
        if (item.child->is_spacer()) {
            item.cross = 0;
        }
    }

    double main_size(Element *child,
                     double main,
                     std::optional<double> cross) const {
        Item item{child};
        measure(
           item,
           main,
           cross);
        return item.main;
    }

    /// Divides the space. Each child gets an equal share of the rest, and the least flexible child picks first,
    /// so that the space that it does not use goes to the others. The spacers pick last.
    /// A share is smaller if the children after it need more than the rest for their smallest sizes.
    std::vector<Item> offer(Proposal proposal) const {
        std::optional<double> const space = axis_ == Axis::Horizontal ? proposal.width : proposal.height;
        std::optional<double> const cross = axis_ == Axis::Horizontal ? proposal.height : proposal.width;
        std::vector<Item> items;
        items.reserve(children().size());
        for (Element *child : children()) {
            items.push_back({child});
        }
        if (!space.has_value() || *space == kInfinity) {
            for (Item &item : items) {
                measure(
                   item,
                   space,
                   cross);
            }
            return items;
        }

        struct Turn {
            bool spacer;
            double flexibility; // the difference between the largest and the smallest size
            double smallest;
            Item *item;
        };
        std::vector<Turn> turns;
        turns.reserve(items.size());
        double reserved = 0; // the smallest sizes of the children that did not pick yet
        for (Item &item : items) {
            double const smallest = main_size(
               item.child,
               0,
               cross);
            turns.push_back({
                item.child->is_spacer(),
                main_size(item.child, kInfinity, cross) - smallest,
                smallest,
                &item,
            });
            reserved += smallest;
        }
        std::ranges::stable_sort(turns, [](Turn const &a, Turn const &b) {
            return std::pair(a.spacer, a.flexibility) < std::pair(b.spacer, b.flexibility);
        });

        double rest = std::max(0.0, *space - gaps());
        for (std::size_t i = 0; i < turns.size(); ++i) {
            auto const same_group = std::count_if(
               turns.begin() + static_cast<std::ptrdiff_t>(i),
               turns.end(),
               [&](Turn const &turn) {
                   return turn.spacer == turns[i].spacer;
               });
            reserved -= turns[i].smallest;
            measure(
               *turns[i].item,
               std::max(0.0, std::min(rest / static_cast<double>(same_group), rest - reserved)),
               cross);
            rest = std::max(0.0, rest - turns[i].item->main);
        }
        return items;
    }

    Axis axis_;
};

class SpacerElement : public Element {
public:
    bool is_spacer() const override {
        return true;
    }

protected:
    Size pick_size(Proposal proposal) override {
        return {proposal.width.value_or(0), proposal.height.value_or(0)};
    }
};

struct ContainerNode : LayoutNode {
    NodeBuilder content;
    explicit ContainerNode(NodeBuilder c)
        : content(std::move(c)) {}
    NodeList build_content() const override {
        return content_scope(content);
    }
    std::size_t identity_salt() const override {
        return content.identity();
    }
};

template <Axis axis>
struct StackNode : ContainerNode {
    Stack options;
    StackNode(Stack o,
              NodeBuilder c)
        : ContainerNode(std::move(c)),
          options(o) {}
    std::unique_ptr<Element> make_element() const override {
        return std::make_unique<StackElement>(axis);
    }
    void update(Element &element) const override {
        static_cast<StackElement &>(element).options = options;
    }
};

struct BoxNode : ContainerNode {
    Alignment align;
    BoxNode(Alignment a,
            NodeBuilder c)
        : ContainerNode(std::move(c)),
          align(a) {}
    std::unique_ptr<Element> make_element() const override {
        return std::make_unique<BoxElement>();
    }
    void update(Element &element) const override {
        static_cast<BoxElement &>(element).align = align;
    }
};

struct SpacerNode : LayoutNode {
    std::unique_ptr<Element> make_element() const override {
        return std::make_unique<SpacerElement>();
    }
};

} // namespace

Chain Row(NodeBuilder content) {
    return Row({}, std::move(content));
}
Chain Row(Stack options,
          NodeBuilder content) {
    return Chain{std::make_shared<StackNode<Axis::Horizontal>>(options, std::move(content))};
}

Chain Column(NodeBuilder content) {
    return Column({}, std::move(content));
}
Chain Column(Stack options,
             NodeBuilder content) {
    return Chain{std::make_shared<StackNode<Axis::Vertical>>(options, std::move(content))};
}

Chain Box(NodeBuilder content) {
    return Box({}, std::move(content));
}
Chain Box(Alignment align,
          NodeBuilder content) {
    return Chain{std::make_shared<BoxNode>(align, std::move(content))};
}

Chain Spacer() {
    return Chain{std::make_shared<SpacerNode>()};
}

} // namespace composi::layout

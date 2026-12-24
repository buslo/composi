#pragma once

#include "visual.hpp"

#include "compose/layout/element.hpp"
#include "compose/layout/node.hpp"

#include <memory>
#include <unordered_map>
#include <vector>

namespace compose::appkit {

/// The lines between the rows of a Section. Each one has a layer, so that it can move with its row.
class RowLinesElement : public layout::Element, public Visual {
public:
    ~RowLinesElement() override;

    struct Line {
        layout::Element const *row; // the one below the line
        double place;               // from the top edge
    };
    std::vector<Line> lines;

    CALayer *layer() const override { return layer_; }
    NSArray<CALayer *> *parts() const override { return layer_.sublayers; }
    void placed() override;

protected:
    layout::Size pick_size(layout::Proposal proposal) override;

private:
    CALayer *layer_ = [CALayer layer];
    std::unordered_map<layout::Element const *, CALayer *> layers_; // by row
};

/// The element of the box of a Section. Its children are a RowLinesElement and a Column with the rows.
/// Only the layout knows the rows, because a component in the content can declare any number of them.
class RowsElement : public layout::Element {
public:
    static constexpr double kPaddingX = 12;
    static constexpr double kPaddingY = 8;

protected:
    layout::Size pick_size(layout::Proposal proposal) override;
    void place_children(layout::Proposal proposal, layout::Size size) override;
};

/// `wrapped` is the Column. Its spacing is two times kPaddingY.
struct RowsNode : layout::WrapperNode {
    using WrapperNode::WrapperNode;
    NodeList build_content() const override;
    std::unique_ptr<layout::Element> make_element() const override { return std::make_unique<RowsElement>(); }
};

} // namespace compose::appkit

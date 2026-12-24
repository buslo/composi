#include "rows.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <utility>

namespace compose::appkit {
namespace {

struct RowLinesNode : layout::LayoutNode {
    std::unique_ptr<layout::Element> make_element() const override { return std::make_unique<RowLinesElement>(); }
};

layout::Proposal inside(layout::Proposal proposal) {
    auto const less = [](std::optional<double> space, double padding) { return space.transform([=](double value) { return std::max(0.0, value - 2 * padding); }); };
    return {less(proposal.width, RowsElement::kPaddingX), less(proposal.height, RowsElement::kPaddingY)};
}

} // namespace

RowLinesElement::~RowLinesElement() { detach(layer_); }

layout::Size RowLinesElement::pick_size(layout::Proposal proposal) { return {proposal.width.value_or(0), proposal.height.value_or(0)}; }

void RowLinesElement::placed() {
    double const scale = layer_.contentsScale;
    auto old = std::exchange(layers_, {});
    for (Line const &line : lines) {
        CALayer *layer = old[line.row];
        old.erase(line.row);
        if (layer == nil) {
            layer = [CALayer layer];
            CGColorRef color = CGColorCreateSRGB(0.5, 0.5, 0.5, 0.3); // visible on a light and on a dark window
            layer.backgroundColor = color;
            CGColorRelease(color);
            [layer_ addSublayer:layer];
        }
        layer.frame = CGRectMake(0, std::round(line.place * scale) / scale, layer_.bounds.size.width, 1 / scale);
        layers_[line.row] = layer;
    }
    for (auto const &[row, layer] : old) {
        [layer removeFromSuperlayer];
    }
}

layout::Size RowsElement::pick_size(layout::Proposal proposal) {
    layout::Size const rows = children()[1]->measure(inside(proposal));
    return {proposal.width.value_or(rows.width + 2 * kPaddingX), rows.height + 2 * kPaddingY};
}

void RowsElement::place_children(layout::Proposal proposal, layout::Size size) {
    auto &lines = static_cast<RowLinesElement &>(*children()[0]);
    Element &column = *children()[1];
    column.place({kPaddingX, kPaddingY}, inside(proposal));
    lines.lines.clear();
    for (std::size_t i = 1; i < column.children().size(); ++i) {
        lines.lines.push_back({column.children()[i], column.children()[i]->frame().origin.y}); // the padding above the row and the one around the column are equal
    }
    lines.place({kPaddingX, 0}, layout::Size{std::max(0.0, size.width - 2 * kPaddingX), size.height});
}

NodeList RowsNode::build_content() const { return {std::make_shared<RowLinesNode>(), wrapped}; }

} // namespace compose::appkit

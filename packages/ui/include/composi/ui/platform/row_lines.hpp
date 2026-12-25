#pragma once

#include "composi/composition/node.hpp"
#include "composi/layout/element.hpp"

#include <vector>

/// The lines between the rows of a Section. The section places them after its layout, because only then it knows its rows.
namespace composi::ui {

/// The platform draws `lines` across the width of the element. Each line is one pixel high, and it moves with its row in an animation.
class RowLinesElement : public layout::Element {
public:
    struct Line {
        layout::Element const *row; // the one below the line
        double place;               // from the top edge
    };
    std::vector<Line> lines;

protected:
    layout::Size pick_size(layout::Proposal proposal) override {
        return {proposal.width.value_or(0), proposal.height.value_or(0)};
    }
};

/// The platform makes a LayoutNode whose element is a RowLinesElement.
NodePtr row_lines();

} // namespace composi::ui

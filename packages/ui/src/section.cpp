#include "composi/ui/platform/locals.hpp"
#include "composi/ui/platform/look.hpp"
#include "composi/ui/platform/row_lines.hpp"

#include "composi/layout/node.hpp"
#include "composi/ui/widgets.hpp"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace composi::ui {
namespace {

constexpr double kPaddingX = 12;
constexpr double kPaddingY = 8;

Proposal inside(Proposal proposal) {
    auto const less = [](std::optional<double> space, double padding) {
        return space.transform([=](double value) {
            return std::max(0.0, value - 2 * padding);
        });
    };
    return {less(proposal.width, kPaddingX), less(proposal.height, kPaddingY)};
}

/// The box of a Section. Its children are a RowLinesElement and a Column with the rows.
/// Only the layout knows the rows, because a component in the content can declare any number of them.
class RowsElement : public Element {
protected:
    Size pick_size(Proposal proposal) override {
        Size const rows = children()[1]->measure(inside(proposal));
        return {proposal.width.value_or(rows.width + 2 * kPaddingX), rows.height + 2 * kPaddingY};
    }
    void place_children(Proposal proposal,
                        Size size) override {
        auto &lines = static_cast<RowLinesElement &>(*children()[0]);
        Element &column = *children()[1];
        column.place({kPaddingX, kPaddingY}, inside(proposal));
        lines.lines.clear();
        for (std::size_t i = 1; i < column.children().size(); ++i) {
            lines.lines.push_back({column.children()[i], column.children()[i]->frame().origin.y}); // the padding above the row and the one around the column are equal
        }
        lines.place({kPaddingX, 0}, Size{std::max(0.0, size.width - 2 * kPaddingX), size.height});
    }
};

/// `wrapped` is the Column. Its spacing is two times kPaddingY.
struct RowsNode : WrapperNode {
    using WrapperNode::WrapperNode;
    NodeList build_content() const override {
        return {row_lines(), wrapped};
    }
    std::unique_ptr<Element> make_element() const override {
        return std::make_unique<RowsElement>();
    }
};

} // namespace

Chain Section(NodeBuilder content) {
    return Section(SectionOptions{}, std::move(content));
}
Chain Section(std::string header,
              NodeBuilder content) {
    return Section(SectionOptions{.header = std::move(header)}, std::move(content));
}
Chain Section(SectionOptions options,
              NodeBuilder content) {
    return Column(
       {
           .spacing = 6,
           .align = Align::Start,
       },
       [=] {
           if (options.header.content()) {
               Row(
                  {.spacing = 8},
                  options.header.content())
                  | Font{.weight = Weight::Semibold}
                  | Padding{kPaddingX, 0};
           }
           Chain rows = Column(
              {
                  .spacing = 2 * kPaddingY,
                  .align = Align::Start,
              },
              [=] {
                  ProvideLocal(
                     in_section,
                     true,
                     content);
              });
           Chain{std::make_shared<RowsNode>(std::move(rows).release())} | Background{[] {
               Fill(RoundedRectangle{8}, kBoxGray);
           }};
           if (options.footer.content()) {
               Column(
                  {
                      .spacing = 6,
                      .align = Align::Start,
                  },
                  options.footer.content())
                  | Font{.size = 11}
                  | Foreground{kTextGray}
                  | Padding{kPaddingX, 0};
           }
       });
}

} // namespace composi::ui

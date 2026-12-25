#include "composi/ui/table.hpp"

#include "composi/ui/platform/component.hpp"
#include "composi/ui/platform/locals.hpp"
#include "composi/ui/platform/look.hpp"
#include "composi/ui/platform/platform.hpp"
#include "composi/ui/widgets.hpp"

#include "composi/layout/node.hpp"
#include "composi/reactive/remember.hpp"
#include "composi/reactive/state.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace composi::ui {
namespace {

void plain_row(TableStyleConfiguration const &configuration,
               bool striped) {
    bool const strong = configuration.is_selected && configuration.is_focused;
    Chain row = configuration.cells()
                | Padding{10, 5}
                | Background{[=] {
                      if (configuration.is_selected || configuration.is_hovered) {
                          Fill(
                             RoundedRectangle{6},
                             strong ? accent_color() : configuration.is_selected ? kButtonGray
                                                                                 : kBoxGray);
                      } else if (striped && !configuration.is_header && configuration.index % 2 == 1) {
                          Fill(RoundedRectangle{6}, Color{0.5, 0.5, 0.5, 0.07});
                      }
                  }}
                | fade(false, configuration.is_enabled);
    if (configuration.is_header) {
        std::move(row)
           | Font{
               .size = 12,
               .weight = Weight::Medium,
           }
           | Foreground{kTextGray};
    } else if (strong) {
        std::move(row) | Foreground{kWhite};
    }
}

} // namespace

TableStyle const TableStyle::Plain{[](TableStyleConfiguration const &configuration) {
    plain_row(configuration, false);
}};
TableStyle const TableStyle::Striped{[](TableStyleConfiguration const &configuration) {
    plain_row(configuration, true);
}};

namespace {

Local<TableStyle> const table_style{TableStyle::Plain}; // after the style, because it copies it

using Columns = std::vector<detail::TableColumnData>;
using Widths = std::vector<double>;

constexpr double kGap = 12;   // between two columns
constexpr double kHandle = 9; // the part around the line that takes the drag

/// The columns without a width share the rest. If each column has one, the last column takes the rest.
/// In a small space, the last columns become narrow first.
Widths widths_in(Columns const &columns,
                 double space) {
    space -= kGap * static_cast<double>(columns.size() - 1);
    bool const all_fixed = std::ranges::all_of(columns, [](auto const &column) {
        return column.width.has_value();
    });
    auto const is_flexible = [&](std::size_t i) {
        return !columns[i].width || (all_fixed && i + 1 == columns.size());
    };
    Widths widths;
    double rest = space;
    double flexible = 0;
    for (std::size_t i = 0; i < columns.size(); ++i) {
        widths.push_back(is_flexible(i) ? columns[i].min : std::max(columns[i].min, *columns[i].width));
        rest -= widths.back();
        flexible += is_flexible(i) ? 1 : 0;
    }
    for (std::size_t i = columns.size(); i-- > 0;) {
        if (rest >= 0 && is_flexible(i)) {
            widths[i] += rest / flexible;
        } else if (rest < 0) {
            double const less = std::min(-rest, widths[i] - columns[i].min);
            widths[i] -= less;
            rest += less;
            if (rest >= 0) {
                break;
            }
        }
    }
    return widths;
}

/// Its children are one cell for each column. In the header, a handle for each line between two columns comes after them.
class ColumnsElement : public Element {
public:
    Columns columns;
    std::shared_ptr<Widths> placed; // of the header, for the drag

protected:
    Size pick_size(Proposal proposal) override {
        double height = 0;
        double ideal = 0;
        if (!proposal.width) {
            for (std::size_t i = 0; i < columns.size(); ++i) {
                ideal += columns[i].width.value_or(columns[i].min) + (i > 0 ? kGap : 0);
            }
        }
        double const width = proposal.width.value_or(ideal);
        Widths const widths = widths_in(columns, width);
        for (std::size_t i = 0; i < columns.size(); ++i) {
            height = std::max(height, children()[i]->measure({widths[i], std::nullopt}).height);
        }
        return {width, height};
    }
    void place_children(Proposal,
                        Size size) override {
        Widths const widths = widths_in(columns, size.width);
        double x = 0;
        for (std::size_t i = 0; i < columns.size(); ++i) {
            Proposal const offer{widths[i], std::nullopt};
            children()[i]->place(
               {x, (size.height - children()[i]->measure(offer).height) / 2},
               offer);
            x += widths[i] + kGap;
            if (columns.size() + i < children().size()) {
                children()[columns.size() + i]->place(
                   {x - (kGap + kHandle) / 2, 0},
                   {kHandle, size.height});
            }
        }
        if (placed) {
            *placed = widths;
        }
    }
};

struct ColumnsNode : LayoutNode {
    Columns columns;
    std::shared_ptr<Widths> placed;
    NodeBuilder parts; // declares the children
    ColumnsNode(Columns c,
                std::shared_ptr<Widths> p,
                NodeBuilder n)
        : columns(std::move(c)),
          placed(std::move(p)),
          parts(std::move(n)) {}
    NodeList build_content() const override {
        return parts.build();
    }
    std::unique_ptr<Element> make_element() const override {
        return std::make_unique<ColumnsElement>();
    }
    void update(Element &element) const override {
        auto &own = static_cast<ColumnsElement &>(element);
        own.columns = columns;
        own.placed = placed;
    }
};

/// What the header and the rows share.
struct Shared {
    std::shared_ptr<detail::TableData const> data;
    State<std::vector<std::optional<double>>> dragged; // the widths after a drag, or empty

    /// Reads the State, so only the header and the visible rows run again during a drag.
    Columns columns() const {
        Columns result = data->columns;
        std::vector<std::optional<double>> const widths = *dragged;
        if (widths.size() == result.size()) { // the app can add a column
            for (std::size_t i = 0; i < result.size(); ++i) {
                result[i].width = widths[i];
            }
        }
        return result;
    }

    /// Declares `cell(i)` in each column, and then the handles.
    Chain row(std::function<void(std::size_t)> cell,
              std::shared_ptr<Widths> placed = nullptr,
              NodeBuilder handles = {}) const {
        return component([*this, cell = std::move(cell), placed = std::move(placed), handles = std::move(handles)] {
            Columns const all = columns();
            (Chain{std::make_shared<ColumnsNode>(
                all,
                placed,
                [=] {
                    for (std::size_t i = 0; i < all.size(); ++i) {
                        Box([=] {
                            cell(i);
                        }) | Frame{
                            .width = kInfinity,
                            .align = {all[i].align, Align::Center},
                        };
                    }
                    if (handles) {
                        handles();
                    }
                })}
             | MaxLines{1});
        });
    }
};

/// The title of one column, with the click that sorts.
void title(detail::TableColumnData const &column,
           std::size_t i,
           State<TableSort> sort) {
    component([=] {
        TableSort const now = *sort;
        bool const is_sorted = now.column == i;
        Chain label = Row({.spacing = 4}, [=] {
            Text(column.title);
            if (is_sorted) {
                Chevron(now.descending ? Direction::Down : Direction::Up);
            }
        });
        if (column.can_sort) {
            std::move(label)
               | Frame{
                   .width = kInfinity,
                   .align = {column.align, Align::Center},
               }
               | OnClick{[=] {
                     sort = TableSort{i, is_sorted && !now.descending};
                 }}
               | Accessibility{
                   .role = Role::Button,
                   .label = column.title,
                   .value = !is_sorted ? "" : now.descending ? "Descending"
                                                             : "Ascending",
               };
        }
    });
}

/// The line after column `i`. A drag moves space from one side to the other, so the Table stays full.
void handle(Shared const &shared,
            std::size_t i,
            std::shared_ptr<Widths> const &placed) {
    component([=] {
        auto const pressed = remember([] {
            return std::make_shared<Widths>();
        });
        Fill(Rectangle{}, kLineGray)
           | Frame{
               .width = 1,
               .height = 14,
           }
           | Frame{kInfinity, kInfinity}
           | OnDrag{[=](Drag const &drag) {
                 if (drag.phase == DragPhase::Begin) {
                     *pressed = *placed;
                     return;
                 }
                 Columns const all = shared.columns();
                 Widths next = *pressed;
                 if (next.size() != all.size()) {
                     return;
                 }
                 double const least = all[i].min - next[i];
                 double const moved = std::clamp(
                    drag.at.x - drag.start.x,
                    std::min(0.0, least),
                    std::max(0.0, next[i + 1] - all[i + 1].min));
                 next[i] += moved;
                 next[i + 1] -= moved;
                 std::vector<std::optional<double>> widths(next.begin(), next.end());
                 auto flexible = std::ranges::find_last_if(all, [](auto const &column) {
                     return !column.width;
                 });
                 if (!flexible.empty()) {
                     widths[static_cast<std::size_t>(flexible.begin() - all.begin())].reset(); // it still takes the rest in a larger window
                 }
                 shared.dragged = std::move(widths);
             }}
           | Cursor{CursorShape::ResizeHorizontal};
    });
}

} // namespace

Chain operator|(Chain chain,
                TableStyle style) {
    return wrap_locals(std::move(chain), {table_style.with(std::move(style))});
}

Chain detail::table(TableData table) {
    return component([data = std::make_shared<TableData const>(std::move(table))] {
        if (data->columns.empty()) {
            return;
        }
        State own_sort{TableSort{}};
        State<TableSort> const sort = data->sort.value_or(own_sort);
        State dragged{std::vector<std::optional<double>>{}};
        Shared const shared{data, dragged};
        auto const placed = remember([] {
            return std::make_shared<Widths>();
        });
        TableStyle const style = table_style.current();
        bool const is_enabled = !is_disabled.current();

        TableRows rows = data->rows(*sort);
        ListData list = std::move(rows.list);
        list.padding = {8, 4};
        list.draw = [=, cell = std::move(rows.cell)](std::size_t i,
                                                     ListStyleConfiguration configuration) {
            return draw_control<TableStyleConfiguration>(
               style,
               {
                   .cells = [=] {
                       return shared.row([=](std::size_t column) {
                           cell(i, column);
                       });
                   },
                   .index = i,
                   .is_selected = configuration.is_selected,
                   .is_hovered = configuration.is_hovered,
                   .is_focused = configuration.is_focused,
                   .is_enabled = configuration.is_enabled,
               });
        };
        NodeBuilder const handles = [=] {
            for (std::size_t i = 0; i + 1 < data->columns.size(); ++i) {
                handle(
                   shared,
                   i,
                   placed);
            }
        };
        Column([=] {
            draw_control<TableStyleConfiguration>(
               style,
               {
                   .cells = [=] {
                       return shared.row(
                          [=](std::size_t i) {
                              title(
                                 data->columns[i],
                                 i,
                                 sort);
                          },
                          placed,
                          handles);
                   },
                   .is_header = true,
                   .is_enabled = is_enabled,
               })
               | Padding{8, 0};
            Fill(Rectangle{}, kLineGray) | Frame{.height = 1};
            detail::list(list);
        });
    });
}

} // namespace composi::ui

#pragma once

#include "composi/ui/list.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

/// A List with columns. The user can select rows, sort them, and change the widths of the columns:
///   Table(ids, selected, {
///       {.title = "Name", .cell = [=](int id) { Text(file(id).name); }, .less = [=](int a, int b) { return file(a).name < file(b).name; }},
///       {.title = "Size", .cell = [=](int id) { Text(size_of(id)); }, .width = 80, .align = Align::End},
///   });
namespace composi::ui {

/// One column of a Table: its title, its cells, and its order.
template <class Id>
struct TableColumn {
    std::string title;
    std::function<void(Id const &)> cell; // draws the content of one row. A text has one line

    /// The width at the start. The columns without one share the rest of the space. The user can drag the line between two columns.
    std::optional<double> width = {};
    double min = 50;
    Align align = Align::Start;

    /// The order of two rows. With it, a click on the title sorts the rows by this column, and a second click turns the order around.
    std::function<bool(Id const &, Id const &)> less = {};
};

/// The column that sorts the rows.
struct TableSort {
    std::optional<std::size_t> column = {}; // its place in the columns. Without one, the rows keep the order of the app
    bool descending = false;
    bool operator==(TableSort const &) const = default;
};

/// The order and the actions of a Table.
template <class Id>
struct TableOptions {
    /// Give a State to set the first order, or to read the order. Without one, the Table holds it.
    std::optional<State<TableSort>> sort = {};

    std::function<Chain(Id const &, Chain)> around_row = {}; // as in ListOptions
    std::function<void(Id const &)> on_open = {};            // as in ListOptions
};

namespace detail {

struct TableColumnData {
    std::string title;
    std::optional<double> width;
    double min = 0;
    Align align = Align::Start;
    bool can_sort = false;
};

/// The rows in one order.
struct TableRows {
    ListData list;
    std::function<void(std::size_t row, std::size_t column)> cell;
};

struct TableData {
    std::vector<TableColumnData> columns;
    std::function<TableRows(TableSort const &)> rows;
    std::optional<State<TableSort>> sort;
};
Chain table(TableData data);

} // namespace detail

/// Shows one row for each of `ids`, below a header with the titles. The selection, the keys, and the ids work as in a List, and it also creates only the visible rows.
/// The Table sorts a copy of the ids. Rows that are equal in the column keep the order of the app.
template <std::equality_comparable Id>
    requires requires(Id const &id) { std::hash<Id>{}(id); }
Chain Table(std::vector<Id> ids,
            std::type_identity_t<ListSelection<Id>> selection,
            std::type_identity_t<std::vector<TableColumn<Id>>> columns,
            std::type_identity_t<TableOptions<Id>> options = {}) {
    detail::TableData data{.sort = options.sort};
    for (TableColumn<Id> const &column : columns) {
        data.columns.push_back({
            column.title,
            column.width,
            column.min,
            column.align,
            static_cast<bool>(column.less),
        });
    }
    data.rows = [ids = std::move(ids), selection, columns = std::make_shared<std::vector<TableColumn<Id>> const>(std::move(columns)), options](TableSort const &sort) {
        std::vector<Id> all = ids;
        if (sort.column && *sort.column < columns->size() && (*columns)[*sort.column].less) {
            auto const &less = (*columns)[*sort.column].less;
            std::ranges::stable_sort(all, [&](Id const &a, Id const &b) {
                return sort.descending ? less(b, a) : less(a, b);
            });
        }
        auto const shared = std::make_shared<std::vector<Id> const>(std::move(all));
        return detail::TableRows{
            .list = detail::list_data<Id>(
               shared,
               selection,
               {},
               {
                   .around_row = options.around_row,
                   .on_open = options.on_open,
               }),
            .cell = [=](std::size_t row, std::size_t column) {
                (*columns)[column].cell((*shared)[row]);
            },
        };
    };
    return detail::table(std::move(data));
}

} // namespace composi::ui

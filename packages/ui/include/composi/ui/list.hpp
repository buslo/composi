#pragma once

#include "composi/ui/control_style.hpp"

#include "composi/composition/chain.hpp"
#include "composi/composition/node_builder.hpp"
#include "composi/layout/modifiers.hpp"
#include "composi/reactive/state.hpp"

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <type_traits>
#include <unordered_set>
#include <utility>
#include <vector>

/// A long list of rows that the user can select:
///   State<std::optional<int>> selected{std::nullopt};
///   List(ids, selected, [=](int id) { message_row(id); });
/// With a `State<std::vector<int>>`, the user can select more than one row.
namespace composi::ui {

/// Where a List reads and writes its selection.
template <class Id>
class ListSelection {
public:
    /// One row, or none.
    ListSelection(State<std::optional<Id>> state)
        : read([=] {
              auto const one = *state;
              return one ? std::vector<Id>{*one} : std::vector<Id>{};
          }),
          write([=](std::vector<Id> ids) {
              state = ids.empty() ? std::nullopt : std::optional<Id>(std::move(ids.front()));
          }) {}

    /// Each number of rows, in the order of the list. A click with shift or cmd adds rows, and so do the arrow keys with shift. On Windows, it is Ctrl.
    ListSelection(State<std::vector<Id>> state)
        : read([=] {
              return *state;
          }),
          write([=](std::vector<Id> ids) {
              state = std::move(ids);
          }),
          is_multiple(true) {}

    /// One row that something else holds, such as a NavigationPath: `{open_id, [=](int id) { path.select(Thread{id}); }}`.
    ListSelection(std::optional<Id> selected,
                  std::function<void(Id const &)> select)
        : read([=] {
              return selected ? std::vector<Id>{*selected} : std::vector<Id>{};
          }),
          write([=](std::vector<Id> const &ids) {
              if (!ids.empty()) {
                  select(ids.front());
              }
          }) {}

    std::function<std::vector<Id>()> read;
    std::function<void(std::vector<Id>)> write;
    bool is_multiple = false;
};

/// The space, the actions, and the footer of a List.
template <class Id>
struct ListOptions {
    double spacing = 0;            // between the rows
    layout::Padding padding{8, 8}; // around all rows. It scrolls with them

    /// Adds modifiers around a whole row, together with what the ListStyle draws. For example, it makes the row a Draggable:
    ///   .around_row = [](int id, Chain row) { return std::move(row) | Draggable{MailId{id}}; }
    /// It is in the component of the row, so it can have a State.
    std::function<Chain(Id const &, Chain)> around_row = {};

    /// Runs on a double click, and on Enter for the row that the user selected last.
    std::function<void(Id const &)> on_open = {};

    /// Comes after the last row, and scrolls with the rows. It exists only near the visible part, and the user cannot select it: `[=] { LoadMoreRow(mails); }`.
    NodeBuilder footer = {};
};

namespace detail {

/// The rows by their place in the list.
struct ListData {
    std::vector<std::size_t> keys;
    std::function<void(std::size_t)> row;
    std::function<std::vector<std::size_t>()> selected; // sorted
    std::function<void(std::vector<std::size_t> const &)> select;
    std::function<void(std::size_t)> open;                          // or empty
    std::function<Chain(std::size_t, Chain)> around;                // or empty
    std::function<Chain(std::size_t, ListStyleConfiguration)> draw; // or empty for the ListStyle
    NodeBuilder footer;                                             // or empty
    bool is_multiple = false;
    double spacing = 0;
    layout::Padding padding{0};
};
Chain list(ListData data);

template <class Id>
ListData list_data(std::shared_ptr<std::vector<Id> const> all,
                   ListSelection<Id> const &selection,
                   std::function<void(Id const &)> const &row,
                   ListOptions<Id> const &options);

} // namespace detail

/// Shows one row for each of `ids`, in a Scroll of its own. It creates only the rows near the visible part, as a LazyColumn does.
/// Each id needs a std::hash and must be there only one time. `row` draws the content of a row, and a ListStyle draws what is around it.
/// A press selects a row, and the list then has the focus. The up and down arrows, Home, and End move the selection and scroll to it.
/// With more than one selected row, cmd-A selects all rows. A button in a row keeps its own clicks.
/// A press on one of several selected rows keeps them until the release, so the user can drag them together.
template <std::equality_comparable Id>
    requires requires(Id const &id) { std::hash<Id>{}(id); }
Chain List(std::vector<Id> ids,
           std::type_identity_t<ListSelection<Id>> selection,
           std::type_identity_t<std::function<void(Id const &)>> row,
           std::type_identity_t<ListOptions<Id>> options = {}) {
    return detail::list(detail::list_data<Id>(
       std::make_shared<std::vector<Id> const>(std::move(ids)),
       selection,
       row,
       options));
}

template <class Id>
detail::ListData detail::list_data(std::shared_ptr<std::vector<Id> const> all,
                                   ListSelection<Id> const &selection,
                                   std::function<void(Id const &)> const &row,
                                   ListOptions<Id> const &options) {
    ListData data{
        .row = [=](std::size_t i) {
            row((*all)[i]);
        },
        .selected = [all, read = selection.read] {
            auto const chosen = read();
            std::unordered_set<Id> const set(chosen.begin(), chosen.end());
            std::vector<std::size_t> places;
            for (std::size_t i = 0; i < all->size() && !set.empty(); ++i) {
                if (set.contains((*all)[i])) {
                    places.push_back(i);
                }
            }
            return places;
        },
        .select = [all, write = selection.write](std::vector<std::size_t> const &places) {
            std::vector<Id> chosen;
            for (std::size_t const i : places) {
                chosen.push_back((*all)[i]);
            }
            write(std::move(chosen));
        },
        .footer = options.footer,
        .is_multiple = selection.is_multiple,
        .spacing = options.spacing,
        .padding = options.padding,
    };
    data.keys.reserve(all->size());
    std::ranges::transform(
       *all,
       std::back_inserter(data.keys),
       std::hash<Id>{});
    if (options.on_open) {
        data.open = [all, open = options.on_open](std::size_t i) {
            open((*all)[i]);
        };
    }
    if (options.around_row) {
        data.around = [all, around = options.around_row](std::size_t i, Chain chain) {
            return around((*all)[i], std::move(chain));
        };
    }
    return data;
}

} // namespace composi::ui

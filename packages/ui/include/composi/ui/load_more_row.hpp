#pragma once

#include "composi/composition/chain.hpp"

#include <functional>
#include <optional>
#include <string>

namespace composi::ui {
namespace detail {

/// What a LoadMoreRow reads from the query. `ui` does not know the query package.
struct LoadMoreData {
    std::function<bool()> has_more;
    std::function<bool()> is_loading; // any load
    std::function<std::optional<std::string>()> error;
    std::function<void()> load;
};
Chain load_more_row(LoadMoreData data);

} // namespace detail

/// The last row of a list with pages, for a PagedQuery: `LoadMoreRow(mails)`. It loads the next page when it appears, and shows a Spinner.
/// After an error, it shows the text and a "Try again" button. It shows nothing after the last page.
/// Put it into the `footer` of a List, or as the last item into a LazyColumn, because only these create it when the user comes near it.
template <class PagedQuery>
    requires requires(PagedQuery const &query) { query.load_more(); query.more_failure()->message(); }
Chain LoadMoreRow(PagedQuery const &query) {
    return detail::load_more_row({
        .has_more = [=] {
            return query.has_more();
        },
        .is_loading = [=] {
            bool const all = query.is_loading();
            return query.is_loading_more() || all;
        },
        .error = [=] {
            auto const failure = query.more_failure();
            return failure ? std::optional(failure->message()) : std::nullopt;
        },
        .load = query.load_more,
    });
}

} // namespace composi::ui

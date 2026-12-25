#pragma once

#include "composi/query/query.hpp"

#include <concepts>
#include <memory>
#include <optional>
#include <source_location>
#include <utility>

namespace composi {

/// Reads a list one page at a time. The input is the one of the first page:
///   PagedQuery<ListMails> const mails{{.folder = folder}};
///   mails.match({
///       {when::value, [=](std::vector<Mail> const &all) {
///           Scroll([=] {
///               LazyColumn(all.size(), ...);
///               LoadMoreRow(mails); // from composi/ui
///           });
///       }},
///   });
/// value() and match() give the items of all loaded pages, and each `id` is there only one time. See `next` in method.hpp.
/// The rest is the same as for a Query. A reload, also the one after a mutation, reads all loaded pages again, so the user keeps the place.
template <PagedMethod M>
class PagedQuery : public detail::Reader<detail::PagedEntry<M>> {
    using Base = detail::Reader<detail::PagedEntry<M>>;

public:
    using Input = InputOf<M>;
    using Item = ItemOf<M>;

    explicit PagedQuery(Input input,
                        std::source_location site = std::source_location::current())
        : PagedQuery(
             std::move(input),
             QueryOptions{},
             site) {}
    PagedQuery(Input input,
               QueryOptions options,
               std::source_location site = std::source_location::current())
        : Base(
             "PagedQuery",
             input,
             options,
             site),
          load_more{this->reload} {}

    /// For a method without an input.
    explicit PagedQuery(std::source_location site = std::source_location::current())
        requires std::same_as<Input, NoInput>
        : PagedQuery(
             NoInput{},
             QueryOptions{},
             site) {}

    /// True if the list has a page that is not here yet.
    bool has_more() const {
        *this->entry()->version;
        return this->entry()->value && this->entry()->value->next.has_value();
    }

    /// True while the next page loads. is_loading() is for the first load and for a reload.
    bool is_loading_more() const {
        return *this->entry()->loading_more;
    }

    /// The error of the last load_more, or nothing. The items stay, and the next load_more tries the same page again.
    std::optional<Failure> more_failure() const {
        return *this->entry()->more_failure;
    }

    /// An action that adds the next page. It does nothing after the last page, or during another load.
    struct LoadMore {
        typename Base::Reload target;
        void operator()() const {
            if (auto const alive = target.core.lock()) {
                target.entry->load_more(*alive);
            }
        }
    };
    LoadMore load_more;
};

} // namespace composi

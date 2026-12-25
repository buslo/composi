#pragma once

#include "composi/query/client.hpp"
#include "composi/query/method.hpp"

#include <concepts>
#include <cstddef>
#include <memory>
#include <utility>

namespace composi {

/// Changes what the queries show while a mutation runs. The static function `optimistic` of its method gets one. See method.hpp.
/// Each function changes the value in place. It runs again if a newer value arrives, so capture with [=], and set a value instead of a toggle.
class QueryPatch {
public:
    /// Changes the value for one input: `patch.update<GetMail>(id, [=](Mail &mail) { mail.starred = true; })`.
    /// For a method with `next`, the value is the std::vector of all loaded items.
    template <QueryMethod M, std::invocable<detail::ShownBy<M> &> F>
    void update(InputOf<M> const &input,
                F change) {
        add<M>([=](InputOf<M> const &one, detail::ShownBy<M> &value) {
            if (one == input) {
                change(value);
            }
        });
    }

    /// Changes the value for each input in the cache: `patch.update<ListMails>([=](ListMails::Input const &input, std::vector<Mail> &mails) { ... })`.
    /// The function can leave out the input.
    template <QueryMethod M, class F>
        requires std::invocable<F const &, InputOf<M> const &, detail::ShownBy<M> &> || std::invocable<F const &, detail::ShownBy<M> &>
    void update(F change) {
        if constexpr (std::invocable<F const &, InputOf<M> const &, detail::ShownBy<M> &>) {
            add<M>(std::move(change));
        } else {
            add<M>([change = std::move(change)](InputOf<M> const &, detail::ShownBy<M> &value) {
                change(value);
            });
        }
    }

private:
    template <QueryMethod M>
    friend class Mutation;
    QueryPatch(detail::QueryCore &core,
               std::size_t mutation)
        : core_(core),
          mutation_(mutation) {}

    template <class M, class F>
    void add(F const &change) {
        using Entry = typename detail::EntryType<M>::type;
        core_.template for_each<Entry>([&](Entry &entry) {
            entry.patch(mutation_, [change, input = entry.input](void *value) {
                change(input, *static_cast<detail::ShownBy<M> *>(value));
            });
        });
    }

    detail::QueryCore &core_;
    std::size_t mutation_;
};

} // namespace composi

#pragma once

#include "composi/query/key.hpp"

#include <chrono>
#include <concepts>
#include <optional>
#include <stop_token>
#include <type_traits>
#include <utility>

/// A method describes one request. It is a type with a static function `run`:
///   struct GetProfile {
///       static Profile run(Api &api, int const &id, std::stop_token stop);
///   };
/// `run` works on another thread. It returns the value, or throws. It can block, but it must have a time limit or look at `stop`.
/// The session, here `Api`, is a type of the app. More than one thread uses it at the same time.
/// The input and the value must be plain data without a State. The input needs ==.
/// A method without an input has the form `run(Api &api, std::stop_token stop)`.
///
/// `run` of a Mutation can return void. Its `stop` never asks for a stop, so it needs a time limit.
///
/// A method can also have these static members:
///   static constexpr std::chrono::seconds stale_time{30};  // how long a value is fresh. The default is 5 seconds
///   static QueryKey key(int const &id);                    // for client.invalidate(). The default is QueryKey::of<GetProfile>()
///
/// With `save` and `restore`, the value goes into the folder of the QueryClient, and the next start of the app shows it until the new one arrives:
///   static std::string save(Profile const &value);       // on another thread, in a format that you select
///   static Profile restore(std::string const &text);     // on the UI thread. It throws if it cannot read the text
///   static std::string file_name(Input const &input);    // a different text for each input, or an empty one for a value that stays in memory
/// `file_name` is only necessary if the input is a struct. A PagedQuery saves its first page.
///
/// A method that reads a list one page at a time, for a PagedQuery, needs `next`. `run` returns a std::vector, or a type with a vector `items`,
/// and each item has an `id`:
///   static std::optional<Input> next(Input const &input, Page const &page);  // the input of the next page, or nothing after the last one
///
/// For a Mutation, `invalidates` gives the keys of the queries that load again after a success:
///   static std::vector<QueryKey> invalidates(Move const &input, Mail const &output);  // or only the input, or no parameter
/// `optimistic` changes what the queries show until the real value arrives. After an error, the old values come back:
///   static void optimistic(QueryPatch &patch, Move const &input) {
///       patch.update<GetMail>(input.id, [=](Mail &mail) { mail.folder = input.folder; });
///   }
namespace composi {

/// The input of a method that has none.
struct NoInput {
    bool operator==(NoInput const &) const = default;
};

namespace detail {

template <class Run>
struct RunTraits;
template <class Out, class S, class In>
struct RunTraits<Out (*)(S &, In, std::stop_token)> {
    using Output = Out;
    using Session = S;
    using Input = std::remove_cvref_t<In>;
};
template <class Out, class S>
struct RunTraits<Out (*)(S &, std::stop_token)> {
    using Output = Out;
    using Session = S;
    using Input = NoInput;
};

template <class M>
using Traits = RunTraits<decltype(&M::run)>;

} // namespace detail

template <class M>
concept QueryMethod = requires { typename detail::Traits<M>::Output; } && std::equality_comparable<typename detail::Traits<M>::Input>;

template <QueryMethod M>
using InputOf = typename detail::Traits<M>::Input;
template <QueryMethod M>
using OutputOf = typename detail::Traits<M>::Output;

namespace detail {

template <class Page>
auto const &items_of(Page const &page) {
    if constexpr (requires { page.items; }) {
        return page.items;
    } else {
        return page;
    }
}

} // namespace detail

/// A method with `next`.
template <class M>
concept PagedMethod = QueryMethod<M> && requires(InputOf<M> const &input, OutputOf<M> const &page) {
    { M::next(input, page) } -> std::convertible_to<std::optional<InputOf<M>>>;
    detail::items_of(page).begin()->id;
};
template <PagedMethod M>
using ItemOf = std::remove_cvref_t<decltype(*detail::items_of(std::declval<OutputOf<M> const &>()).begin())>;

namespace detail {

template <class M>
OutputOf<M> run_method(typename Traits<M>::Session &session,
                       InputOf<M> const &input,
                       std::stop_token stop) {
    if constexpr (std::same_as<InputOf<M>, NoInput>) {
        return M::run(session, std::move(stop));
    } else {
        return M::run(
           session,
           input,
           std::move(stop));
    }
}

template <class M>
std::chrono::steady_clock::duration stale_time_of() {
    if constexpr (requires { M::stale_time; }) {
        return M::stale_time;
    } else {
        return std::chrono::seconds(5);
    }
}

template <class M>
QueryKey key_of(InputOf<M> const &input) {
    if constexpr (requires { M::key(input); }) {
        return M::key(input);
    } else if constexpr (requires { M::key(); }) {
        return M::key();
    } else {
        return QueryKey::of<M>();
    }
}

} // namespace detail
} // namespace composi

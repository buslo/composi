#pragma once

#include "composi/query/client.hpp"
#include "composi/query/failure.hpp"
#include "composi/query/method.hpp"
#include "composi/query/query_patch.hpp"

#include "composi/reactive/remember.hpp"
#include "composi/reactive/scope.hpp"
#include "composi/reactive/slot_value.hpp"
#include "composi/reactive/state.hpp"

#include <concepts>
#include <cstddef>
#include <exception>
#include <functional>
#include <memory>
#include <optional>
#include <source_location>
#include <type_traits>
#include <utility>
#include <vector>

namespace composi {
namespace detail {

/// A function that can leave out its parameters.
template <class... Args>
class ResultHandler {
public:
    ResultHandler() = default;

    template <class F>
        requires(!std::same_as<std::remove_cvref_t<F>, ResultHandler> && (std::invocable<F &, Args...> || std::invocable<F &>) )
    ResultHandler(F function) {
        if constexpr (std::invocable<F &, Args...>) {
            call_ = std::move(function);
        } else {
            call_ = [function = std::move(function)](Args...) mutable {
                function();
            };
        }
    }

    explicit operator bool() const {
        return static_cast<bool>(call_);
    }
    void operator()(Args... args) const {
        call_(args...);
    }

private:
    std::function<void(Args...)> call_;
};

template <class Output>
struct SuccessHandler {
    using type = ResultHandler<Output const &>;
};
template <>
struct SuccessHandler<void> {
    using type = ResultHandler<>;
};

/// What a component can show about its Mutation.
struct MutationState {
    State<bool> loading{false};
    State<std::optional<Failure>> failure{std::nullopt};
    std::size_t running = 0;
    bool failure_read = false; // a component shows the error
};

[[noreturn]] void throw_no_client();
void log_failure(Failure const &failure);

/// Makes the State of a Mutation. It belongs to no component, because the request can end after the component.
std::shared_ptr<MutationState> make_mutation_state();

template <class M>
std::vector<QueryKey> invalid_keys([[maybe_unused]] InputOf<M> const &input,
                                   [[maybe_unused]] std::shared_ptr<void const> const &value) {
    if constexpr (requires { M::invalidates(); }) {
        return M::invalidates();
    } else if constexpr (requires { M::invalidates(input); }) {
        return M::invalidates(input);
    } else if constexpr (requires { &M::invalidates; }) {
        return M::invalidates(input, *std::static_pointer_cast<OutputOf<M> const>(value));
    } else {
        return {};
    }
}

} // namespace detail

/// What happens after one call of a Mutation. Both functions run on the UI thread, and can leave out the parameter.
template <QueryMethod M>
struct MutationOptions {
    typename detail::SuccessHandler<OutputOf<M>>::type on_success = {};
    detail::ResultHandler<Failure const &> on_error = {};
};

/// Changes data with one method. Declare it in a component, and call it in an action:
///   Mutation<MoveMail> const move;
///   Button("Archive", [=] { move({id, Folder::Archive}, {.on_success = close}); }) | Disabled{move.is_loading()};
/// After a success, each query loads again whose key is in the static function `invalidates` of the method. See method.hpp.
/// The request continues if the component goes away, and its functions still run.
/// Two calls make two requests, and the second one starts after the first one, so they arrive in order. Other methods do not wait.
/// With the static function `optimistic`, the queries show the change at once.
/// An error without `on_error` writes a line to the log, except if the component reads failure().
/// It can be the `on_save` of a Draft. A copy is cheap, so capture it with [=].
template <QueryMethod M>
class Mutation {
public:
    using Input = InputOf<M>;
    using Output = OutputOf<M>;
    using Options = MutationOptions<M>;

    explicit Mutation(std::source_location site = std::source_location::current()) {
        Scope &scope = detail::require_scope("Mutation");
        auto &slot = detail::slot_at<Slot>(
           scope,
           site,
           [] {
               return std::make_unique<Slot>();
           });
        auto const &core = detail::current_query_client().core_;
        if (slot.core.lock() != core) {
            slot.core = core;
            slot.state = detail::make_mutation_state();
        }
        core_ = slot.core;
        state_ = slot.state;
    }

    void operator()(Input input,
                    Options options = {}) const {
        start(std::move(input), std::move(options));
    }

    /// For a method without an input.
    void operator()() const
        requires std::same_as<Input, NoInput>
    {
        start({}, {});
    }
    void operator()(Options options) const
        requires std::same_as<Input, NoInput>
    {
        start({}, std::move(options));
    }

    /// Calls `done` at the end, with the error or with null. A Draft uses it.
    template <std::same_as<std::function<void(std::exception_ptr)>> Done>
    void operator()(Input input,
                    Done done) const {
        start(
           std::move(input),
           {
               .on_success = [=] {
                   done(nullptr);
               },
               .on_error = [=](Failure const &failure) {
                   done(failure.error());
               },
           });
    }

    /// True while a request runs. It subscribes, as `*` on a State does.
    bool is_loading() const {
        return *state_->loading;
    }

    /// The error of the last call, or nothing. The next call removes it.
    std::optional<Failure> failure() const {
        state_->failure_read = true;
        return *state_->failure;
    }

private:
    struct Slot : SlotValue {
        std::weak_ptr<detail::QueryCore> core;
        std::shared_ptr<detail::MutationState> state;
    };

    void start(Input input,
               Options options) const {
        auto const core = core_.lock();
        if (!core) {
            detail::throw_no_client();
        }
        std::size_t const id = core->template mutate<M>(
           input,
           [state = state_, input, options = std::move(options)](detail::QueryCore &alive,
                                                                 std::shared_ptr<void const> const &value,
                                                                 std::exception_ptr const &error) {
               --state->running;
               state->loading = state->running > 0;
               if (error) {
                   Failure const failure{error};
                   state->failure = failure;
                   if (options.on_error) {
                       options.on_error(failure);
                   } else if (!state->failure_read) {
                       detail::log_failure(failure);
                   }
                   return;
               }
               alive.invalidate(detail::invalid_keys<M>(input, value));
               if (options.on_success) {
                   if constexpr (std::is_void_v<Output>) {
                       options.on_success();
                   } else {
                       options.on_success(*std::static_pointer_cast<Output const>(value));
                   }
               }
           });
        ++state_->running;
        state_->loading = true;
        state_->failure = std::nullopt;
        if constexpr (requires(QueryPatch &patch) { M::optimistic(patch, input); }) {
            QueryPatch patch{*core, id};
            M::optimistic(patch, input);
        }
    }

    std::weak_ptr<detail::QueryCore> core_;
    std::shared_ptr<detail::MutationState> state_;
};

} // namespace composi

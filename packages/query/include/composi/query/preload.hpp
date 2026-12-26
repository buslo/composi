#pragma once

#include "composi/query/client.hpp"
#include "composi/query/method.hpp"

#include "composi/reactive/scope.hpp"

#include <memory>
#include <type_traits>

namespace composi {

/// Loads a value, or the first page of a list, before the user needs it. Declare it in a component, and call it in an action:
///   Preload<GetMail> const preload;
///   Text(mail.subject) | OnHover{[=] { preload(mail.id); }};
/// A Query with the same input then has the value at once, or uses the request that still runs.
/// It does nothing if the cache has a fresh value, or if a component shows the value. An error is not visible, and the Query tries again.
/// The request continues if the component goes away. A copy is cheap, so capture it with [=].
template <QueryMethod M>
class Preload {
public:
    Preload() {
        detail::require_scope("Preload");
        core_ = detail::current_query_client().core_;
    }

    void operator()(std::type_identity_t<InputOf<M>> const &input = {}) const {
        if (auto const core = core_.lock()) {
            detail::preload<M>(*core, input);
        }
    }

private:
    std::weak_ptr<detail::QueryCore> core_;
};

} // namespace composi

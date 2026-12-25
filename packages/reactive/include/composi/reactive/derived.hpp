#pragma once

#include "composi/reactive/cell.hpp"
#include "composi/reactive/scope.hpp"

#include <concepts>
#include <functional>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>

namespace composi {

/// A read-only value that is computed from other cells and cached. Copies share one cache.
/// Readers run again only when the computed value changes.
template <class T>
class Derived {
    static_assert(
       std::equality_comparable<T>,
       "Derived<T> requires T == T for the recompute equality gate");

public:
    explicit Derived(std::function<T()> compute)
        : impl_(std::make_shared<Impl>(std::move(compute))) {}

    /// Returns the cached value, and subscribes the active scope.
    T const &operator*() const {
        impl_->cell.record_read();
        return *impl_->value;
    }

    /// Returns the cached value, and does not subscribe.
    T const &peek() const {
        return *impl_->value;
    }

private:
    struct Impl {
        std::function<T()> compute;
        CellBase cell;
        std::optional<T> value;
        Scope scope;

        explicit Impl(std::function<T()> fn)
            : compute(std::move(fn)),
              scope([this] {
                  recompute();
              }) {
            cell.set_producer(&scope);
            scope.run();
        }

        void recompute() {
            T next = compute();
            if (value.has_value() && *value == next) {
                return;
            }
            value = std::move(next);
            cell.invalidate();
        }
    };

    std::shared_ptr<Impl> impl_;
};

/// Creates a Derived from a function: `derived([=] { return *a + *b; })`.
template <class F>
auto derived(F f) -> Derived<std::decay_t<std::invoke_result_t<F &>>> {
    using T = std::decay_t<std::invoke_result_t<F &>>;
    return Derived<T>{std::function<T()>(std::move(f))};
}

} // namespace composi

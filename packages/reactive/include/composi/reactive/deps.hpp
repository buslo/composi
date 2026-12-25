#pragma once

#include "composi/reactive/state.hpp"

#include <memory>
#include <tuple>
#include <utility>

namespace composi {

/// The values that an effect captures. When one of them changes, the effect starts again with its new captures.
class Deps {
public:
    /// No values: the effect keeps the captures of its first run.
    Deps() = default;

    template <class Tuple>
    explicit Deps(std::in_place_t,
                  Tuple values)
        : values_(std::make_shared<Values<Tuple>>(std::move(values))) {}

    /// Both objects must come from the same call site.
    bool operator==(Deps const &other) const {
        if (!values_ || !other.values_) {
            return values_ == other.values_;
        }
        return values_->equals(*other.values_);
    }

private:
    struct Base {
        virtual ~Base() = default;
        virtual bool equals(Base const &other) const = 0;
    };
    template <class Tuple>
    struct Values : Base {
        Tuple values;
        explicit Values(Tuple v)
            : values(std::move(v)) {}
        bool equals(Base const &other) const override {
            auto const *same = dynamic_cast<Values const *>(&other);
            return same != nullptr && same->values == values;
        }
    };

    std::shared_ptr<Base const> values_;
};

namespace detail {

template <class T>
T dep_value(T value) {
    return value;
}

/// A State counts as changed when it is a different State. The effect already tracks the value inside it.
template <class T>
StateCell<T> const *dep_value(State<T> const &state) {
    return state.cell();
}

} // namespace detail

/// Collects the keys of an effect. A node returns them from Node::sink_deps().
template <class... T>
Deps deps(T const &...values) {
    return Deps(std::in_place, std::make_tuple(detail::dep_value(values)...));
}

} // namespace composi

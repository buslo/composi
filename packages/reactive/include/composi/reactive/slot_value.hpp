#pragma once

#include <utility>

namespace composi {

/// The owning base of the content of one scope slot.
struct SlotValue {
    virtual ~SlotValue() = default;

    /// Runs before the scope frees any slot, so that an effect cleanup can still use the other slots.
    virtual void stop() {}
};

/// Boxes a value that remember() stores.
template <class T>
struct Holder : SlotValue {
    T value;
    explicit Holder(T v)
        : value(std::move(v)) {}
};

} // namespace composi

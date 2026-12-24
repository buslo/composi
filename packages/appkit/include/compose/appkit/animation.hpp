#pragma once

#include "compose/composition/chain.hpp"
#include "compose/reactive/deps.hpp"
#include "compose/reactive/state.hpp"

#include <concepts>

/// Motion between two states of an element.
namespace compose::appkit {

enum class Curve { EaseInOut,
                   EaseOut, // starts at full speed, for an answer to the user
                   Linear };

struct AnimationOptions {
    double duration = 0.2; // in seconds
    Curve curve = Curve::EaseInOut;
};

/// Moves everything inside the element to its new look when `value` changes:
///   Box({*on ? Align::End : Align::Start, Align::Center}, knob) | Animated{*on};
/// It animates the place, the Opacity, and the color of a Fill. A Fill, an Image, and a Clip also change their size step by step.
/// Another change, such as a resize of the window, applies at once. A new element appears at once too.
/// The State and the clicks do not wait for the end. With "Reduce motion" in the system settings, nothing moves.
struct Animated {
    Deps key;
    AnimationOptions options;

    template <std::equality_comparable T>
    explicit Animated(T const &value, AnimationOptions how = {}) : key(deps(value)), options(how) {}

    /// Give the value of a State: `Animated{*on}`.
    template <class T>
    explicit Animated(State<T> const &state, AnimationOptions how = {}) = delete;
};
Chain operator|(Chain chain, Animated animated);

} // namespace compose::appkit

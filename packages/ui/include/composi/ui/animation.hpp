#pragma once

#include "composi/composition/chain.hpp"
#include "composi/layout/geometry.hpp"
#include "composi/reactive/deps.hpp"
#include "composi/reactive/state.hpp"

#include <concepts>

/// Motion between two states of an element.
namespace composi::ui {

/// How the speed of a motion changes.
enum class Curve {
    EaseInOut,
    EaseOut, // starts at full speed, for an answer to the user
    Linear
};

/// The time and the speed of a motion.
struct AnimationOptions {
    double duration = 0.2; // in seconds
    Curve curve = Curve::EaseInOut;
    double delay = 0; // in seconds, before the motion starts. The element keeps its old look until then

    bool operator==(AnimationOptions const &) const = default;
};

/// Moves everything inside the element to its new look when `value` changes:
///   Box({*on ? Align::End : Align::Start, Align::Center}, knob) | Animated{*on};
/// It animates the place, the Opacity, and the color of a Fill. A Fill, an Image, and a Clip also change their size step by step.
/// Another change, such as a resize of the window, applies at once. For an element that appears, use Transition.
/// The State and the clicks do not wait for the end. With "Reduce motion" in the system settings, nothing moves.
struct Animated {
    Deps key;
    AnimationOptions options;

    template <std::equality_comparable T>
    explicit Animated(T const &value,
                      AnimationOptions how = {})
        : key(deps(value)),
          options(how) {}

    /// Give the value of a State: `Animated{*on}`.
    template <class T>
    explicit Animated(State<T> const &state,
                      AnimationOptions how = {}) = delete;
};
Chain operator|(Chain chain,
                Animated animated);

/// The look that an element comes from when it appears, and goes to when it disappears:
///   if (*open) {
///       details() | Transition{.scale = 0.95};
///   }
/// It must be the outermost modifier. The element must appear or disappear alone, and not together with the elements around it.
/// An element that disappears takes no space, no click, and no key at once. Only its picture stays until the end.
/// It does nothing for a row of a LazyColumn or of a LazyRow, because a scroll adds and removes these too.
struct Transition {
    double opacity = 0;
    double scale = 1;                   // around the center
    layout::Point offset = {};          // to the right and down
    layout::Point offset_fraction = {}; // the same as a part of its own size: {1, 0} is its whole width to the right
    AnimationOptions animation = {};

    bool operator==(Transition const &) const = default;
};
Chain operator|(Chain chain,
                Transition transition);

/// The same with another look for each direction:
///   row() | AsymmetricTransition{
///       .enter = {.offset = {0, -8}, .animation = {.delay = 0.1}},
///       .exit = {.animation = {.duration = 0.1}},
///   };
/// A duration of 0 turns one direction off.
struct AsymmetricTransition {
    Transition enter = {};
    Transition exit = {};

    bool operator==(AsymmetricTransition const &) const = default;
};
Chain operator|(Chain chain,
                AsymmetricTransition transition);

} // namespace composi::ui

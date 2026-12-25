#pragma once

#include "visual.hpp"

#include "composi/layout/element.hpp"
#include "composi/ui/animation.hpp"

namespace composi::ui {

/// An element that can appear and disappear step by step: a TransitionElement or an OverlayElement.
/// For the way out, its C++ elements go away at once and only the composition visuals stay, so no old State can get a write.
class TransitioningElement {
public:
    virtual ~TransitioningElement() = default;

    /// True if it came alone, and not together with its parent. animate_in_once() then does something.
    bool is_inserted = false;

    /// False in a lazy stack, because a scroll adds and removes the rows there.
    bool can_leave = true;

    /// Starts the way in, if the element came alone. Call it after the layout of the whole window.
    virtual void animate_in_once() = 0;

    /// Starts the way out, and returns its duration in seconds. 0 removes the visual at once.
    virtual double start_exit() = 0;
};

/// True if motion makes sense: the window is visible, and the user did not turn off the animations.
bool can_animate(Visual const &visual);

/// Moves `target` between its normal look and the look of `transition`. `size` is the one of the element, in pixels.
void animate_in(wuc::Visual const &target, Transition const &transition, float2 size, double scale);
void animate_out(wuc::Visual const &target, Transition const &transition, float2 size, double scale);

/// Starts the way out of an element that the reconciler removes now, and keeps its visual until the end.
void begin_exit(layout::Element &element);

} // namespace composi::ui

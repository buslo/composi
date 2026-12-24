#pragma once

#include "visual.hpp"

#include "compose/appkit/animation.hpp"
#include "compose/layout/element.hpp"

namespace compose::appkit {

/// An element that can appear and disappear step by step: a TransitionElement or an OverlayElement.
/// For the way out, its C++ elements go away at once and only the native views stay, so no old State can get a write.
class TransitioningElement {
public:
    virtual ~TransitioningElement() = default;

    /// True if it came alone, and not together with its parent. animate_in_once() then does something.
    bool is_inserted = false;

    /// False in a lazy stack, because a scroll adds and removes the rows there.
    bool can_leave = true;

    /// Starts the way in, if the element came alone. The view must be in its window, so call it after the layout of the whole window.
    virtual void animate_in_once() = 0;

    /// Starts the way out, and returns its duration in seconds. 0 removes the view at once.
    virtual double start_exit() = 0;
    virtual NSView *transition_view() const = 0;
};

/// True if motion makes sense: the window is visible, and the user did not turn on "Reduce motion".
bool can_animate(NSView *view);

/// Moves the layer of `view` between its normal look and the look of `transition`.
void animate_in(NSView *view, Transition const &transition);
void animate_out(NSView *view, Transition const &transition);

/// Starts the way out of an element that the reconciler removes now. Until finish_exit(), detach() keeps the native views.
/// Returns false if the element disappears at once.
bool begin_exit(layout::Element &element);

/// Call it after the C++ elements are gone. The native view removes itself after its animation.
void finish_exit();

/// True for a view that only stays for its animation. It takes no clicks, and the Placer leaves it in its place.
bool is_leaving(NSView *view);

} // namespace compose::appkit

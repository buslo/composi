#pragma once

#include "pass_view.hpp"
#include "visual.hpp"

#include "composi/layout/element.hpp"
#include "composi/ui/animation.hpp"

/// The view of an element that can have a way out. It takes no clicks then.
@interface ComposiTransitionView : ComposiPassView
@end

namespace composi::ui {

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
/// With `from_shown`, the way in starts from what the user sees, because a way out still runs.
void animate_in(NSView *view,
                Transition const &transition,
                bool from_shown = false);
void animate_out(NSView *view,
                 Transition const &transition);

/// Starts the way out of an element that the reconciler removes now. Until finish_exit(), detach() keeps the native views.
/// Returns false if the element disappears at once.
bool begin_exit(layout::Element &element);

/// Call it after the C++ elements are gone. The native view removes itself after its animation.
void finish_exit();

/// Starts the way out of a view whose element stays alive but is hidden now. Returns false if the view disappears at once.
bool begin_hide(NSView *view,
                Transition const &transition);

/// Stops that way out, because the element is visible again. Returns false if none runs.
bool stop_hide(NSView *view);

/// Starts the way in of an element that was hidden. Give it the result of stop_hide().
void animate_back(NSView *view,
                  Transition const &transition,
                  bool was_leaving);

/// True if a view is in a window, and not in a part that only stays for its animation.
bool is_in_use(NSView *view);

/// True for a view that only stays for its animation. It takes no clicks, and the Placer leaves it in its place.
bool is_leaving(NSView *view);

} // namespace composi::ui

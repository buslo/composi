#pragma once

#include "transition.hpp"
#include "visual.hpp"

#include "composi/layout/node.hpp"
#include "composi/ui/animation.hpp"

#include <optional>

namespace composi::ui {

/// The element of KeptAlive. It has a view, so that the Placer can take the layers of the content out of the window too.
class KeptAliveView : public layout::KeptAliveElement, public Visual {
public:
    ~KeptAliveView() override {
        detach(view_);
    }
    NSView *view() const override {
        return view_;
    }
    CALayer *layer() const override {
        return view_.layer;
    }

    std::optional<AsymmetricTransition> transition;

    /// Remembers the view with the focus, and starts the way out. Call it before the view leaves the window.
    void hide();

    /// Stops the way out. Call it before the view gets its new place.
    void show() {
        was_leaving_ = stop_hide(view_);
    }

    /// Starts the way in, and gives the focus back in the next OverlayElement::move_focus(), if nothing else has it.
    /// The view must be in the window.
    void come_back();

private:
    ComposiTransitionView *view_ = [[ComposiTransitionView alloc] initWithFrame:NSZeroRect];
    __weak NSView *focus_ = nil;
    bool was_leaving_ = false;
};

} // namespace composi::ui

#pragma once

#include "visual.hpp"

#include "compose/appkit/widgets.hpp"
#include "compose/layout/node.hpp"

#include <optional>

@class ComposeDragView;

namespace compose::appkit {

/// The element of WindowDragBox: a view that moves the window.
class DragBoxElement : public layout::WrapperElement, public Visual {
public:
    DragBoxElement();
    ~DragBoxElement() override;

    std::optional<Alignment> window_buttons;

    NSView *view() const override;
    CALayer *layer() const override;

    /// True if `window` has a drag box. Then the other parts of the window do not move it.
    static bool is_in(NSWindow *window);

    /// The box that has the buttons of `window`, or null.
    static DragBoxElement const *with_buttons(NSWindow *window);

protected:
    Size pick_size(Proposal proposal) override;

private:
    ComposeDragView *view_;
};

} // namespace compose::appkit

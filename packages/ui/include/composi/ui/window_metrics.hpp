#pragma once

#include "composi/composition/local.hpp"
#include "composi/layout/geometry.hpp"

namespace composi::ui {

/// The close, minimize, and zoom buttons of the system, where they are in front of the content of the window.
struct WindowButtons {
    /// False with a title bar, because the buttons are then outside of the content.
    bool visible = false;

    /// The top corner that has them: Start is the left one, as on macOS, and End is the right one, as on Windows.
    layout::Align edge = layout::Align::Start;

    /// The size of all three together, with the space around them.
    double width = 0;
    double height = 0;

    /// The width to keep free at one side of the top row, or 0 if the buttons are not there.
    double width_at(layout::Align side) const { return visible && side == edge ? width : 0; }

    bool operator==(WindowButtons const &) const = default;
};

/// What the system puts in front of the content of a window, or keeps for itself.
struct WindowMetrics {
    WindowButtons buttons;
    bool operator==(WindowMetrics const &) const = default;
};

/// The metrics of the window around a component. Each Window gives its own value to its content:
///   Padding{window_metrics.current().buttons.width_at(Align::Start), 0, 0, 0}
/// A WindowDragBox on Windows already keeps its own content clear of the buttons, so do not add the width at the End there.
inline Local<WindowMetrics> const window_metrics{WindowMetrics{}};

} // namespace composi::ui

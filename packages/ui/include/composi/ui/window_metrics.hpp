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
    double width_at(layout::Align side) const {
        return visible && side == edge ? width : 0;
    }

    bool operator==(WindowButtons const &) const = default;
};

/// How much space a window has on one axis, for a layout with more than one form. The tiers have an order: `tier >= SizeTier::Medium`.
enum class SizeTier {
    Compact, // a narrow window, with one column
    Medium,
    Expanded
};

/// The tier of a width in points. Medium starts at 600, and Expanded starts at 840.
constexpr SizeTier width_tier_of(double width) {
    return width < 600 ? SizeTier::Compact : width < 840 ? SizeTier::Medium
                                                         : SizeTier::Expanded;
}

/// The tier of a height in points. Medium starts at 480, and Expanded starts at 900.
constexpr SizeTier height_tier_of(double height) {
    return height < 480 ? SizeTier::Compact : height < 900 ? SizeTier::Medium
                                                           : SizeTier::Expanded;
}

/// The space of a window, and what the system puts in front of its content.
struct WindowMetrics {
    WindowButtons buttons;

    /// The tiers of the content of the window. A component that reads them runs again only when a tier changes, and not at each step of a resize.
    SizeTier width_tier = SizeTier::Expanded;
    SizeTier height_tier = SizeTier::Expanded;

    bool operator==(WindowMetrics const &) const = default;
};

/// The metrics of the window around a component. Each Window gives its own value to its content:
///   Padding{window_metrics.current().buttons.width_at(Align::Start), 0, 0, 0}
///   bool const is_narrow = window_metrics.current().width_tier == SizeTier::Compact;
/// A WindowDragBox on Windows already keeps its own content clear of the buttons, so do not add the width at the End there.
inline Local<WindowMetrics> const window_metrics{WindowMetrics{}};

} // namespace composi::ui

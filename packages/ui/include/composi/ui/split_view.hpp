#pragma once

#include "composi/ui/style.hpp"

#include "composi/composition/chain.hpp"
#include "composi/composition/node_builder.hpp"
#include "composi/layout/geometry.hpp"
#include "composi/reactive/state.hpp"

namespace composi::ui {

/// One of the two sides of a SplitView.
enum class Pane {
    First,
    Second
};

/// The direction of a SplitView, and the limits of its panes.
struct SplitViewOptions {
    layout::Axis axis = layout::Axis::Horizontal; // the panes are side by side. Vertical puts them below each other
    Pane sized = Pane::First;                     // the pane that has the length. The other one gets the rest

    double min = 80; // the limits of the length
    double max = layout::kInfinity;
    double min_rest = 80; // the smallest length of the other pane. It wins over `min`

    /// Hides the pane that has the length, and the line. The other pane gets all the space, and keeps its State.
    /// The content of the hidden pane does not exist. For a motion, use `SplitView(...) | Animated{hidden}` and a Transition in the pane.
    bool hidden = false;

    ColorStyle line = {0.5, 0.5, 0.5, 0.3};
};

/// Two panes with a line between them, which the user can drag. `length` is the width of the first pane:
///   State width{220.0};
///   SplitView(width, {.min = 160, .max = 320}, [] { sidebar(); }, [] { content(); });
/// It takes all the space that the parent offers. For three panes, put a SplitView into a pane.
/// In a small window, the pane is shorter than `length`, and gets its length back when the window grows. Only a drag writes `length`.
Chain SplitView(State<double> length,
                NodeBuilder first,
                NodeBuilder second);
Chain SplitView(State<double> length,
                SplitViewOptions options,
                NodeBuilder first,
                NodeBuilder second);

} // namespace composi::ui

#pragma once

#include "composi/ui/split_view.hpp"

#include "composi/composition/chain.hpp"
#include "composi/composition/node_builder.hpp"
#include "composi/reactive/state.hpp"

namespace composi::ui {

/// The two panes of a SplitView with their line. `first` and `second` each declare one element, also for a hidden pane.
/// With `collapsed`, there is no line. Each pane gets the whole space, and the second one is in front.
/// The panes keep their State, because they stay in their place in the tree.
Chain split_panes(State<double> length,
                  SplitViewOptions options,
                  bool collapsed,
                  NodeBuilder first,
                  NodeBuilder second);

} // namespace composi::ui

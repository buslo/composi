#pragma once

#include "composi/ui/split_view.hpp"

#include "composi/composition/chain.hpp"
#include "composi/composition/node_builder.hpp"
#include "composi/reactive/state.hpp"

#include <optional>

namespace composi::ui {

/// The two panes of a SplitView with their line. `first` and `second` each declare one element, also for a hidden pane.
/// With `collapsed`, it follows if both panes fit. If they do not, each pane gets the whole space, and the second one is in front.
/// The panes keep their State, because they stay in their place in the tree.
Chain split_panes(State<double> length, SplitViewOptions options, std::optional<State<bool>> collapsed, NodeBuilder first, NodeBuilder second);

} // namespace composi::ui

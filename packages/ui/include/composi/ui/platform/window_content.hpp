#pragma once

#include "composi/composition/node.hpp"
#include "composi/composition/node_builder.hpp"
#include "composi/ui/run.hpp"
#include "composi/ui/window_metrics.hpp"

namespace composi::ui {

/// The content of a Window, which gets the metrics of its window. A platform package calls it for its Window.
/// The nodes have the size of the whole window as their proposal, and the size tiers come from that.
NodeList window_content(NodeBuilder const &content,
                        WindowOptions const &options,
                        WindowButtons const &buttons);

} // namespace composi::ui

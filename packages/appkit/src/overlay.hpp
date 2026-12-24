#pragma once

#include "compose/appkit/widgets.hpp"
#include "compose/composition/chain.hpp"
#include "compose/composition/node_builder.hpp"
#include "compose/layout/geometry.hpp"

#include <functional>
#include <optional>

namespace compose::appkit {

enum class OverlayKind { Popover,   // next to its anchor, and a click outside closes it
                         Dialog,    // in the center, and it blocks the window
                         Menu,      // below the start of its anchor, and at least as wide
                         SubMenu }; // on the right side of its anchor

/// Shows `content` in front of the window of `chain` while `open` is true.
/// `at` gives a point in the element that replaces the element as the anchor, for the place of a click.
Chain present(Chain chain, OverlayKind kind, StateFlag open, NodeBuilder content, std::function<std::optional<layout::Point>()> at = {});

} // namespace compose::appkit

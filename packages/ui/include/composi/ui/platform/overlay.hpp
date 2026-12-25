#pragma once

#include "composi/composition/chain.hpp"
#include "composi/composition/node.hpp"
#include "composi/composition/node_builder.hpp"
#include "composi/layout/element.hpp"
#include "composi/layout/geometry.hpp"
#include "composi/ui/widgets.hpp"

#include <functional>
#include <optional>

namespace composi::ui {

enum class OverlayKind { Popover,   // next to its anchor, and a click outside closes it
                         Dialog,    // in the center, and it blocks the window
                         Menu,      // below the start of its anchor, and at least as wide
                         SubMenu }; // on the right side of its anchor

/// The panel with its look around `content`. The platform puts it into its overlay.
NodeList overlay_panel(OverlayKind kind, NodeBuilder const &content);

/// Places the panel in a window. `anchor` is the frame of the element in the window.
/// The panel has the ideal size of its content, but it stays in the window.
/// A platform that shows a menu outside of the window gives the size of the screen, and the anchor in it.
void place_panel(OverlayKind kind, layout::Element &panel, layout::Rect const &anchor, layout::Size window);

/// Shows `content` in front of the window of `chain` while `open` is true.
/// `at` gives a point in the element that replaces the element as the anchor, for the place of a click.
Chain present(Chain chain, OverlayKind kind, StateFlag open, NodeBuilder content, std::function<std::optional<layout::Point>()> at = {});

} // namespace composi::ui

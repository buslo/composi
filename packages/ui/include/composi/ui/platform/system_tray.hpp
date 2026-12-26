#pragma once

#include "composi/composition/chain.hpp"
#include "composi/composition/node_builder.hpp"
#include "composi/layout/element.hpp"
#include "composi/layout/geometry.hpp"
#include "composi/ui/system_tray.hpp"

#include <functional>
#include <memory>
#include <optional>

/// The two parts of a SystemTray that the platform supplies. Both are at the top, next to the windows.
namespace composi::ui {

/// Connects the panel to its icon. The element of the icon writes it.
struct TrayAnchor {
    /// The place of the icon on the screen, from the top left corner, in the units of the platform. Nothing if the system does not know it.
    std::function<std::optional<layout::Rect>()> frame;

    /// True while a mouse button is down on the icon. The panel then stays open, because the icon closes it.
    std::function<bool()> is_pressed;
};

/// The icon. `click` runs after each click on it, with true for a right click. `is_open` shows that a panel is open.
Chain tray_icon(std::shared_ptr<TrayAnchor> anchor,
                SystemTrayOptions options,
                std::function<void(bool is_secondary)> click,
                bool is_open);

/// What a panel shows. A menu starts at the left edge of the icon, and the content is at its center.
enum class TrayPanelKind {
    Content,
    Menu
};

/// The window next to the icon. The platform calls `close` after a click outside of it and after Escape.
Chain tray_panel(TrayPanelKind kind,
                 std::shared_ptr<TrayAnchor const> anchor,
                 std::function<void()> close,
                 NodeBuilder content);

/// The ideal size of the content of `window`, but not larger than `space`, which is the free part of the screen.
layout::Size tray_panel_size(layout::Element const &window,
                             layout::Size space);

/// The place of a panel with this size: below the icon, but always in `space`.
layout::Point tray_panel_place(TrayPanelKind kind,
                               layout::Rect const &icon,
                               layout::Size size,
                               layout::Rect const &space);

} // namespace composi::ui

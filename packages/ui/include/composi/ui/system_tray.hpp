#pragma once

#include "composi/composition/chain.hpp"
#include "composi/composition/node_builder.hpp"
#include "composi/reactive/state.hpp"

#include <optional>
#include <string>

namespace composi::ui {

/// The look and the menu of a SystemTray.
struct SystemTrayOptions {
    /// An image file, as in Image(). An SVG with `currentColor` has the color of the menu bar or of the taskbar.
    std::string icon = {};

    /// A text next to the icon, such as "3". Only macOS shows it.
    std::string title = {};

    /// The help text of the icon, and its name for VoiceOver and Narrator.
    std::string tooltip = {};

    /// True while the content is open. Without it, only the user can open and close the content.
    std::optional<State<bool>> open = {};

    /// The items for a right click. It is the same menu as a ContextMenu, and without content a left click opens it too.
    NodeBuilder menu = {};
};

/// An icon in the menu bar of macOS, or in the taskbar of Windows. Declare it next to the windows, in the content of run():
///   SystemTray({.icon = "mail.svg", .tooltip = "Mail", .menu = [] { MenuItem("Quit", quit); }}, [] { new_mails() | Frame{320, 400}; });
/// A click on the icon opens `content` in a small window next to it, which has the size of the content.
/// A click outside of it and Escape close it, so it starts with a new State each time.
/// While there is an icon, run() does not return after the last window closes. Give the menu an item that calls quit().
Chain SystemTray(SystemTrayOptions options,
                 NodeBuilder content = {});

} // namespace composi::ui

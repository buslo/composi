#pragma once

#include "composi/ui/input.hpp"

#include "composi/composition/chain.hpp"
#include "composi/composition/node_builder.hpp"

#include <functional>
#include <optional>
#include <string>

/// Menus, and the keys for their items and for the buttons.
///
/// The content of a menu runs only while the menu is open. It shows the newest State, and it can use `if` and loops:
///   [=] {
///       MenuItem("Rename", rename);
///       MenuDivider();
///       MenuItem("Pinned", [=] { pinned = !*pinned; }, {.checked = *pinned});
///   }
/// It can contain only a MenuItem, a SubMenu, and a MenuDivider.
namespace composi::ui {

/// Clicks the element from the keyboard: `Button("Save", save) | Shortcut{"s"}` is cmd-S.
/// It clicks the first enabled button or switch inside the element, in the active window. It does nothing behind an open popover or dialog.
/// The usual keys of a dialog need no cmd: `Shortcut{.key = kReturnKey, .command = false}`.
/// A key without cmd and control goes to a text input that has the focus. Only a field for one line gives Return and Escape away.
/// On Windows, a key with Alt does not go to a text input either.
struct Shortcut {
    std::string key; // as in KeyPress: "s" and not "S"
    bool command = true;
    bool shift = false;
    bool option = false;
    bool control = false;
    bool operator==(Shortcut const &) const = default;
};
Chain operator|(Chain chain,
                Shortcut shortcut);

/// The key and the state of a MenuItem.
struct MenuItemOptions {
    /// The item shows this key. Only a MenuBar always listens to it.
    std::optional<Shortcut> shortcut = {};
    bool checked = false;
    bool disabled = false;
};

void MenuItem(std::string title,
              std::function<void()> action,
              MenuItemOptions options = {});
void SubMenu(std::string title,
             NodeBuilder content);
void MenuDivider();

/// A button that opens a menu inside the window. The arrow keys, Return, and Escape work in it, and a click opens a SubMenu:
///   Menu("Add", [=] { MenuItem("File", add_file); });
Chain Menu(std::string label,
           NodeBuilder content);

/// Opens a menu on a right click, or on a click with control, on the element: `row() | ContextMenu{[=] { MenuItem("Delete", remove); }}`.
/// The nearest one around the click wins.
struct ContextMenu {
    NodeBuilder content;
};
Chain operator|(Chain chain,
                ContextMenu menu);

/// Adds native menus to the menu bar: at the top of the screen on macOS, and in the window on Windows. Declare it next to the windows, in the content of run():
///   MenuBar([=] { SubMenu("File", [=] { MenuItem("New", add, {.shortcut = Shortcut{"n"}}); }); });
/// Each SubMenu is one menu, after the standard ones. The standard ones have Quit and the commands for a text.
Chain MenuBar(NodeBuilder content);

/// Runs `action` after this key in any app, also while no window is open. Declare it next to the windows, in the content of run():
///   GlobalShortcut({.key = kSpaceKey, .command = false, .option = true}, [=] { tray_open = !*tray_open; });
/// The key then does nothing else in the other apps, so choose a rare one. If another app has it already, this only writes a line to the log.
Chain GlobalShortcut(Shortcut shortcut,
                     std::function<void()> action);

} // namespace composi::ui

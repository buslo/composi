#pragma once

#include "composi/ui/menu.hpp"

#include "composi/composition/chain.hpp"

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace composi::ui {

/// One button of a Toolbar.
struct ToolbarItem {
    std::string title; // the tooltip, the name for VoiceOver, and the text in the "…" menu. Two items must not have the same one
    std::string icon;  // as for an Image. Without an icon, the button shows the title
    std::function<void()> action;
    std::optional<Shortcut> shortcut = {}; // works for an item in the "…" menu too
    bool active = false;                   // something that is on, such as a filter
    bool disabled = false;
};

/// Buttons at the end of the bar of the screen around it, after the NavigationActions:
///   note(id) | Toolbar{{{.title = "Star", .icon = icons::star, .action = star, .active = is_starred},
///                       {.title = "Delete", .icon = icons::trash, .action = remove}}};
/// In a small space, the last items move into a "…" menu. Put the most important item first.
/// A ToolbarStyle around the NavigationStack changes the look. It does nothing outside of a NavigationStack.
struct Toolbar {
    std::vector<ToolbarItem> items;
};
Chain operator|(Chain chain,
                Toolbar toolbar);

} // namespace composi::ui

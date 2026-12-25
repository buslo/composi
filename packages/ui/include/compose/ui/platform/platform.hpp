#pragma once

#include "compose/ui/menu.hpp"
#include "compose/ui/style.hpp"

#include <string>

/// What our own controls need from the system. Their .cpp files have no other platform code.
namespace compose::ui {

/// The accent color of the system settings, at this moment.
Color accent_color();

/// The keys as a menu shows them: "⇧⌘S".
std::string shortcut_label(Shortcut const &shortcut);

} // namespace compose::ui

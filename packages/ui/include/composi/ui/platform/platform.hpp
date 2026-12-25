#pragma once

#include "composi/ui/menu.hpp"
#include "composi/ui/style.hpp"

#include <string>

/// What our own controls need from the system. Their .cpp files have no other platform code.
namespace composi::ui {

/// The accent color of the system settings, at this moment.
Color accent_color();

/// The keys as a menu shows them: "⇧⌘S".
std::string shortcut_label(Shortcut const &shortcut);

/// The keys that go back in a NavigationStack.
Shortcut back_shortcut();

} // namespace composi::ui

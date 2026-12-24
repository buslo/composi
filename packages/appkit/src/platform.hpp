#pragma once

#include "compose/appkit/menu.hpp"
#include "compose/appkit/style.hpp"

#include <string>

/// What our own controls need from the system. Their .cpp files have no other platform code.
namespace compose::appkit {

/// The accent color of the system settings, at this moment.
Color accent_color();

/// The keys as a menu shows them: "⇧⌘S".
std::string shortcut_label(Shortcut const &shortcut);

} // namespace compose::appkit

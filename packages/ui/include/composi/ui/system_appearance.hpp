#pragma once

#include "composi/ui/style.hpp"

#include "composi/composition/local.hpp"

namespace composi::ui {

/// The light or dark mode of the system settings. A component that reads it runs again when the user changes the mode:
///   ProvideTheme(system_appearance.current() == Appearance::Dark ? kDark : kLight, [] { ... });
/// The app provides it for each Window. A text without a Foreground and a Material already follow the system by themselves.
inline Local<Appearance> const system_appearance{Appearance::Light};

} // namespace composi::ui

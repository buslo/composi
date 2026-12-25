#pragma once

#include "win32.hpp"

#include "composi/ui/style.hpp"

namespace composi::ui {

/// What a material shows behind its tint: a blur of the wallpaper, or of the elements behind it.
/// In a popup, no element is behind it, so it shows a blur of the screen.
/// Null if this Windows has no such effect, or if the user turned off the transparency.
wuc::CompositionBrush make_backdrop(Blend blend,
                                    bool in_popup);

/// The color in front of the backdrop. Without a backdrop, it is opaque.
Color backdrop_tint(Material const &material,
                    bool has_backdrop);

} // namespace composi::ui

#pragma once

#include "compose/appkit/style.hpp"
#include "compose/layout/geometry.hpp"

#include "compose/composition/chain.hpp"

#include <string>

/// Modifiers that change how an element looks, or what the pointer shows on it. Each one makes the element an NSView.
namespace compose::appkit {

/// 0 is invisible, and 1 is the normal state. The element keeps its place and its events.
struct Opacity {
    double value = 1;
};

/// A shadow behind the visible parts of the element. It takes no space in the layout.
struct Shadow {
    ColorStyle color = {0, 0, 0, 0.3};
    double radius = 8;
    layout::Point offset = {0, 2}; // to the right and down
};

/// A help text that appears when the pointer rests on the element.
struct Tooltip {
    std::string text;
};

enum class CursorShape { Arrow,
                         Hand,
                         Text,
                         Crosshair,
                         NotAllowed,
                         Grab,
                         Grabbing,
                         ResizeHorizontal,
                         ResizeVertical };

/// The shape of the pointer on the element.
struct Cursor {
    CursorShape shape = CursorShape::Arrow;
};

Chain operator|(Chain chain, Opacity opacity);
Chain operator|(Chain chain, Shadow shadow);
Chain operator|(Chain chain, Tooltip tooltip);
Chain operator|(Chain chain, Cursor cursor);

} // namespace compose::appkit

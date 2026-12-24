#pragma once

#include "compose/layout/containers.hpp" // IWYU pragma: export
#include "compose/layout/modifiers.hpp"  // IWYU pragma: export

#include "compose/composition/chain.hpp"

#include <functional>
#include <optional>
#include <string>

/// The widgets of the AppKit platform. An element is a CALayer. Only an element with an event is an NSView.
namespace compose::appkit {

using namespace compose::layout;

/// An sRGB color. Each component is between 0 and 1.
struct Color {
  double red = 0;
  double green = 0;
  double blue = 0;
  double alpha = 1;
  bool operator==(Color const &) const = default;
};

struct Shape {
  Color fill = {};
  double radius = 0;
  Color border = {};
  double border_width = 0;
  bool operator==(Shape const &) const = default;
};

/// Fills the space that the parent offers: `Rectangle({.fill = {1, 0, 0}, .radius = 6})`.
Chain Rectangle(Shape shape);

/// A text that wraps at the offered width. Font and TextColor set its style.
Chain Text(std::string text);

/// A label with a background that reacts to a click.
Chain Button(std::string label, std::function<void()> on_click);

enum class Weight { Regular,
                    Medium,
                    Semibold,
                    Bold };

/// Sets the font of each text inside the element: `Column(...) | Font{.size = 13}`.
/// The nearest Font wins, separately for each member. An empty member sets nothing.
struct Font {
  std::optional<double> size = {};
  std::optional<Weight> weight = {};
};

/// Sets the color of each text inside the element. The nearest one wins. The default follows the light or dark appearance.
struct TextColor {
  Color color;
};

/// Runs `action` on a click, and on Space or Enter when the element has the focus.
/// As for a system button, Tab reaches it only if keyboard navigation is on in the system settings.
/// This makes the element an NSView. A click on a part without its own OnClick goes to the nearest one around it.
struct OnClick {
  std::function<void()> action;
};

Chain operator|(Chain chain, Font font);
Chain operator|(Chain chain, TextColor color);
Chain operator|(Chain chain, OnClick on_click);

} // namespace compose::appkit

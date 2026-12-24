#pragma once

#include "compose/appkit/controls.hpp"
#include "compose/appkit/input.hpp"
#include "compose/appkit/style.hpp"

#include "compose/composition/chain.hpp"

#include <functional>

/// The parts that our own controls share.
namespace compose::appkit {

// These grays are visible on a light and on a dark window.
inline constexpr Color kButtonGray{0.5, 0.5, 0.5, 0.25};
inline constexpr Color kBoxGray{0.5, 0.5, 0.5, 0.12};
inline constexpr Color kLineGray{0.5, 0.5, 0.5, 0.3};
inline constexpr Color kTextGray{0.5, 0.5, 0.5};
inline constexpr Color kWhite{1, 1, 1};

/// Puts the background and the click of a button around its content.
Chain button_around(Chain label, std::function<void()> on_click, ButtonStyle style = ButtonStyle::Normal);

enum class Direction { Up,
                       Down,
                       Right };

/// A small gray arrow, for a control that opens or changes something.
Chain Chevron(Direction direction);

/// How a control inside a form gets the focus.
enum class KeyFocus { Control, // as a button: from Tab, if the user turned on "Keyboard navigation"
                      Inside }; // only a view inside it has the focus

/// The same as OnKey, for a control. A click does not move the focus.
Chain control_keys(Chain chain, KeyFocus focus, std::function<bool(KeyPress const &)> action);

} // namespace compose::appkit

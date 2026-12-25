#pragma once

#include "composi/composition/chain.hpp"
#include "composi/layout/geometry.hpp"

#include <functional>
#include <string>

/// The events of the pointer and of the keyboard, for your own controls.
namespace composi::ui {

/// The keys without a character. The other keys have their character, without shift: "s", and not "S".
inline constexpr char const *kReturnKey = "return";
inline constexpr char const *kEscapeKey = "escape";
inline constexpr char const *kTabKey = "tab";
inline constexpr char const *kSpaceKey = "space";
inline constexpr char const *kBackspaceKey = "backspace";
inline constexpr char const *kDeleteKey = "delete"; // removes the text after the cursor
inline constexpr char const *kLeftKey = "left";
inline constexpr char const *kRightKey = "right";
inline constexpr char const *kUpKey = "up";
inline constexpr char const *kDownKey = "down";
inline constexpr char const *kHomeKey = "home";
inline constexpr char const *kEndKey = "end";
inline constexpr char const *kPageUpKey = "page up";
inline constexpr char const *kPageDownKey = "page down";

/// The part of a drag that an event is.
enum class DragPhase {
    Begin, // the press
    Move,
    End
}; // the release

/// The points count from the top left corner that the element has at the press.
/// They thus stay correct if the drag moves the element. They can be outside of the element.
struct Drag {
    DragPhase phase = DragPhase::Begin;
    layout::Point at;     // the pointer
    layout::Point start;  // the place of the press
    layout::Size size;    // of the element, now
    bool command = false; // the keys that are down. On Windows, `command` is the Ctrl key
    bool shift = false;
    int clicks = 1; // 2 for the second press of a double click
};

/// Runs `action` from the press to the release, also while the pointer is outside of the element:
///   track() | OnDrag{[=](Drag const &drag) { value = std::clamp(drag.at.x / drag.size.width, 0.0, 1.0); }}
/// An OnClick or a control inside the element keeps its own clicks. The window does not move with the drag.
struct OnDrag {
    std::function<void(Drag const &)> action;
};

/// One press of a key, with its modifier keys.
struct KeyPress {
    std::string key;
    bool command = false;
    bool shift = false;
    bool option = false;
    bool control = false;
    bool operator==(KeyPress const &) const = default;
};

/// Runs `action` for each key while the focus is on the element or inside it. Return true if you used the key.
/// Otherwise the next OnKey around it gets the key:
///   list() | OnKey{[=](KeyPress const &press) {
///       if (press.key != kDownKey) { return false; }
///       row = *row + 1;
///       return true;
///   }}
/// The element accepts the focus from Tab and from a click. It shows no ring, so use Focused to show the focus.
/// A Shortcut comes first, and a text input inside the element keeps the keys that it uses.
struct OnKey {
    std::function<bool(KeyPress const &)> action;
};

Chain operator|(Chain chain,
                OnDrag on_drag);
Chain operator|(Chain chain,
                OnKey on_key);

} // namespace composi::ui

#pragma once

#include "composi/ui/controls.hpp"
#include "composi/ui/effects.hpp"
#include "composi/ui/input.hpp"
#include "composi/ui/style.hpp"

#include "composi/composition/chain.hpp"
#include "composi/composition/component.hpp"
#include "composi/layout/containers.hpp"
#include "composi/reactive/state.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <utility>

/// The parts that our own controls share.
namespace composi::ui {

// These grays are visible on a light and on a dark window.
inline constexpr Color kButtonGray{0.5, 0.5, 0.5, 0.25};
inline constexpr Color kBoxGray{0.5, 0.5, 0.5, 0.12};
inline constexpr Color kLineGray{0.5, 0.5, 0.5, 0.3};
inline constexpr Color kTextGray{0.5, 0.5, 0.5};
inline constexpr Color kErrorRed{0.88, 0.26, 0.24};
inline constexpr Color kWhite{1, 1, 1};

/// How our own styles show a press and a disabled control.
inline Opacity fade(bool pressed,
                    bool enabled) {
    return {!enabled ? 0.4 : pressed ? 0.6
                                     : 1};
}

/// Draws a control in its own component. The Box makes one element, because a style can declare none or many.
template <class Configuration>
Chain draw_control(ControlStyle<Configuration> const &style,
                   Configuration configuration) {
    return layout::Box([style, configuration = std::move(configuration)] {
        BuildContext::emit(std::make_shared<ComponentNode>(
           [style, configuration] {
               style(configuration);
           },
           style.identity()));
    });
}

/// A button that keeps `style`. Without one, it takes the nearest ButtonStyle.
Chain button_around(std::function<Chain()> label,
                    std::function<void()> on_click,
                    std::optional<ButtonStyle> style);

/// The same as OnClick, but the content draws the pressed and the disabled state. `pressed` is true while the mouse button is down.
Chain drawn_click(Chain chain,
                  std::function<void()> action,
                  State<bool> pressed);

enum class Direction {
    Up,
    Down,
    Right
};

/// A small gray arrow, for a control that opens or changes something.
Chain Chevron(Direction direction);

/// How a control inside a form gets the focus.
enum class KeyFocus {
    Control, // as a button: from Tab, if the user turned on "Keyboard navigation"
    Inside
}; // only a view inside it has the focus

/// The same as OnKey, for a control. A click does not move the focus.
Chain control_keys(Chain chain,
                   KeyFocus focus,
                   std::function<bool(KeyPress const &)> action);

} // namespace composi::ui

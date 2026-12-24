#pragma once

#include "compose/composition/chain.hpp"

#include <concepts>
#include <cstddef>
#include <functional>
#include <type_traits>
#include <typeinfo>
#include <utility>

/// How a control looks. The control keeps its click, its keys, and its role for VoiceOver.
namespace compose::appkit {

/// A function that draws a control from its state. It runs as a component, so it can have its own State:
///   ButtonStyle const pill_button_style{[](ButtonStyleConfiguration const &configuration) {
///       State hovered{false};
///       configuration.label() | Padding{14, 6} | Background{[=] { Fill(Capsule{}, *hovered ? kLight : kDark); }} | Hovered{hovered};
///   }};
template <class Configuration>
class ControlStyle {
public:
    template <std::invocable<Configuration const &> F>
        requires(!std::derived_from<std::decay_t<F>, ControlStyle>)
    explicit ControlStyle(F body) : body_(std::move(body)) {}

    void operator()(Configuration const &configuration) const { body_(configuration); }

    /// A number for the lambda in the source code, so that a new style starts with a new State.
    std::size_t identity() const { return body_.target_type().hash_code(); }

private:
    std::function<void(Configuration const &)> body_;
};

/// The state of a Button.
struct ButtonStyleConfiguration {
    /// Declares the label of the button. Call it once.
    std::function<Chain()> label;
    bool is_pressed = false;
    bool is_enabled = true;
};

/// Sets the look of each Button inside the element: `Column(...) | pill_button_style`. The nearest one wins.
/// A style in the call of the Button wins over all of them. A Menu and a Picker keep their own look.
class ButtonStyle : public ControlStyle<ButtonStyleConfiguration> {
public:
    using ControlStyle::ControlStyle;

    static ButtonStyle const Normal;
    static ButtonStyle const Primary;     // the main action of a window, in the accent color of the system
    static ButtonStyle const Destructive; // an action that deletes something
};

/// The state of a Toggle.
struct ToggleStyleConfiguration {
    bool is_on = false;
    bool is_pressed = false;
    bool is_enabled = true;
};

/// Sets the look of each Toggle inside the element. The nearest one wins. The label of a Toggle is not a part of it.
class ToggleStyle : public ControlStyle<ToggleStyleConfiguration> {
public:
    using ControlStyle::ControlStyle;

    static ToggleStyle const Switch; // the default
};

Chain operator|(Chain chain, ButtonStyle style);
Chain operator|(Chain chain, ToggleStyle style);

} // namespace compose::appkit

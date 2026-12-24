// Button and Toggle: the behavior, and the styles that the library has.
#include "component.hpp"
#include "locals.hpp"
#include "look.hpp"
#include "platform.hpp"

#include "compose/appkit/widgets.hpp"
#include "compose/composition/component.hpp"
#include "compose/reactive/state.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace compose::appkit {
namespace {

constexpr Color kDestructive{0.92, 0.26, 0.21};

Opacity fade(bool pressed, bool enabled) { return {!enabled ? 0.4 : pressed ? 0.6 : 1}; }

void draw_button(ButtonStyleConfiguration const &configuration, std::optional<Color> text, Color back) {
    Chain label = configuration.label();
    Chain colored = text ? std::move(label) | Foreground{*text} : std::move(label);
    std::move(colored) | Padding{12, 5} | Background{[=] { Fill(RoundedRectangle{6}, back); }} | fade(configuration.is_pressed, configuration.is_enabled);
}

/// Draws a control in its own component. The Box makes one element, because a style can declare none or many.
template <class Configuration>
Chain draw(ControlStyle<Configuration> const &style, Configuration configuration) {
    return Box([style, configuration = std::move(configuration)] {
        BuildContext::emit(std::make_shared<ComponentNode>([style, configuration] { style(configuration); }, style.identity()));
    });
}

} // namespace

ButtonStyle const ButtonStyle::Normal{[](ButtonStyleConfiguration const &configuration) { draw_button(configuration, std::nullopt, kButtonGray); }};
ButtonStyle const ButtonStyle::Primary{[](ButtonStyleConfiguration const &configuration) { draw_button(configuration, kWhite, accent_color()); }};
ButtonStyle const ButtonStyle::Destructive{[](ButtonStyleConfiguration const &configuration) { draw_button(configuration, kDestructive, kButtonGray); }};

ToggleStyle const ToggleStyle::Switch{[](ToggleStyleConfiguration const &configuration) {
    Box({configuration.is_on ? Align::End : Align::Start, Align::Center}, [=] {
        Fill(Capsule{}, configuration.is_on ? accent_color() : kLineGray);
        Fill(Circle{}, kWhite, Border{{0, 0, 0, 0.1}}) | Frame{18, 18} | Padding{2, 0};
    }) | Frame{38, 22}
       | fade(configuration.is_pressed, configuration.is_enabled);
}};

namespace {

// After the styles, because each one copies its default.
Local<ButtonStyle> const button_style{ButtonStyle::Normal};
Local<ToggleStyle> const toggle_style{ToggleStyle::Switch};

} // namespace

Chain operator|(Chain chain, ButtonStyle style) { return wrap_locals(std::move(chain), {button_style.with(std::move(style))}); }
Chain operator|(Chain chain, ToggleStyle style) { return wrap_locals(std::move(chain), {toggle_style.with(std::move(style))}); }

Chain button_around(std::function<Chain()> label, std::function<void()> on_click, std::optional<ButtonStyle> style) {
    return component([=] {
        State<bool> const pressed{false};
        bool const enabled = !is_disabled.current();
        drawn_click(draw<ButtonStyleConfiguration>(style ? *style : button_style.current(), {.label = label, .is_pressed = *pressed && enabled, .is_enabled = enabled}), on_click, pressed);
    });
}

Chain Button(std::string label, std::function<void()> on_click, std::optional<ButtonStyle> style) {
    return button_around([label = std::move(label)] { return Text(label); }, std::move(on_click), std::move(style));
}

Chain Button(NodeBuilder label, std::function<void()> on_click, std::optional<ButtonStyle> style) {
    return button_around([label = std::move(label)] { return Row({.spacing = 6}, label); }, std::move(on_click), std::move(style));
}

Chain Toggle(State<bool> on) {
    return component([=] {
        State<bool> const pressed{false};
        bool const enabled = !is_disabled.current();
        bool const is_on = *on;
        drawn_click(draw<ToggleStyleConfiguration>(toggle_style.current(), {.is_on = is_on, .is_pressed = *pressed && enabled, .is_enabled = enabled}), [=] { on = !*on; }, pressed)
            | Accessibility{.role = Role::Toggle, .selected = is_on};
    });
}

} // namespace compose::appkit

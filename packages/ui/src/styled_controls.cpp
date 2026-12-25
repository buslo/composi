// Button and Toggle: the behavior, and the styles that the library has.
#include "composi/ui/platform/component.hpp"
#include "composi/ui/platform/locals.hpp"
#include "composi/ui/platform/look.hpp"
#include "composi/ui/platform/platform.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"
#include "composi/ui/widgets.hpp"

#include <functional>
#include <optional>
#include <string>
#include <utility>

namespace composi::ui {
namespace {

constexpr Color kDestructive{0.92, 0.26, 0.21};

void draw_button(ButtonStyleConfiguration const &configuration,
                 std::optional<Color> text,
                 Color back) {
    Chain label = configuration.label();
    Chain colored = text ? std::move(label) | Foreground{*text} : std::move(label);
    std::move(colored)
       | Padding{12, 5}
       | Background{[=] {
             Fill(RoundedRectangle{6}, back);
         }}
       | fade(configuration.is_pressed, configuration.is_enabled);
}

} // namespace

ButtonStyle const ButtonStyle::Normal{[](ButtonStyleConfiguration const &configuration) {
    draw_button(
       configuration,
       std::nullopt,
       kButtonGray);
}};
ButtonStyle const ButtonStyle::Primary{[](ButtonStyleConfiguration const &configuration) {
    draw_button(
       configuration,
       kWhite,
       accent_color());
}};
ButtonStyle const ButtonStyle::Destructive{[](ButtonStyleConfiguration const &configuration) {
    draw_button(
       configuration,
       kDestructive,
       kButtonGray);
}};

ToggleStyle const ToggleStyle::Switch{[](ToggleStyleConfiguration const &configuration) {
    Box({configuration.is_on ? Align::End : Align::Start, Align::Center}, [=] {
        Fill(Capsule{}, configuration.is_on ? accent_color() : kLineGray);
        Fill(
           Circle{},
           kWhite,
           Border{{0, 0, 0, 0.1}})
           | Frame{18, 18}
           | Padding{2, 0};
    }) | Frame{38, 22}
       | Animated{configuration.is_on, {.duration = 0.15}}
       | fade(configuration.is_pressed, configuration.is_enabled);
}};

namespace {

// After the styles, because each one copies its default.
Local<ButtonStyle> const button_style{ButtonStyle::Normal};
Local<ToggleStyle> const toggle_style{ToggleStyle::Switch};

} // namespace

Chain operator|(Chain chain,
                ButtonStyle style) {
    return wrap_locals(std::move(chain), {button_style.with(std::move(style))});
}
Chain operator|(Chain chain,
                ToggleStyle style) {
    return wrap_locals(std::move(chain), {toggle_style.with(std::move(style))});
}

Chain button_around(std::function<Chain()> label,
                    std::function<void()> on_click,
                    std::optional<ButtonStyle> style) {
    return component([=] {
        State<bool> const pressed{false};
        bool const enabled = !is_disabled.current();
        drawn_click(
           draw_control<ButtonStyleConfiguration>(
              style ? *style : button_style.current(),
              {
                  .label = label,
                  .is_pressed = *pressed && enabled,
                  .is_enabled = enabled,
              }),
           on_click,
           pressed);
    });
}

Chain Button(std::string label,
             std::function<void()> on_click,
             std::optional<ButtonStyle> style) {
    return button_around(
       [label = std::move(label)] {
           return Text(label);
       },
       std::move(on_click),
       std::move(style));
}

Chain Button(NodeBuilder label,
             std::function<void()> on_click,
             std::optional<ButtonStyle> style) {
    return button_around(
       [label = std::move(label)] {
           return Row({.spacing = 6}, label);
       },
       std::move(on_click),
       std::move(style));
}

Chain Toggle(State<bool> on) {
    return component([=] {
        State<bool> const pressed{false};
        bool const enabled = !is_disabled.current();
        bool const is_on = *on;
        drawn_click(
           draw_control<ToggleStyleConfiguration>(
              toggle_style.current(),
              {
                  .is_on = is_on,
                  .is_pressed = *pressed && enabled,
                  .is_enabled = enabled,
              }),
           [=] {
               on = !*on;
           },
           pressed)
           | Accessibility{
               .role = Role::Toggle,
               .selected = is_on,
           };
    });
}

} // namespace composi::ui

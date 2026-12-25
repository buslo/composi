#pragma once

#include "composi/composition/chain.hpp"
#include "composi/composition/node_builder.hpp"
#include "composi/ui/shape.hpp"

#include <concepts>
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>

/// How a control looks. The control keeps its click, its keys, and its role for VoiceOver.
namespace composi::ui {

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

/// What a SliderStyle draws. The slider places the parts, because they depend on the value.
struct SliderParts {
    NodeBuilder track;  // gets the width of the slider, and needs its own height
    NodeBuilder filled; // from the start to the center of the knob, as high as the track
    NodeBuilder knob;   // needs its own size. Without it, the filled part ends at the value
};

/// The state of a Slider.
struct SliderStyleConfiguration {
    double fraction = 0; // the place of the value between the minimum and the maximum, from 0 to 1
    bool is_dragging = false;
    bool is_enabled = true;

    /// Declares the slider with these parts. Call it once, because a drag works only on it:
    ///   configuration.place_parts({
    ///       .track = [] { Fill(Capsule{}, gray) | Frame{.height = 8}; },
    ///       .filled = [] { Fill(Capsule{}, green); },
    ///       .knob = [] { Fill(Circle{}, white) | Frame{24, 24}; },
    ///   });
    std::function<Chain(SliderParts)> place_parts;
};

/// Sets the look of each Slider inside the element. The nearest one wins.
class SliderStyle : public ControlStyle<SliderStyleConfiguration> {
public:
    using ControlStyle::ControlStyle;

    static SliderStyle const Normal;
};

/// The state of a Picker.
struct PickerStyleConfiguration {
    std::vector<std::string> labels;              // one for each choice
    std::optional<std::size_t> selected_index = {}; // nothing if no choice has the value of the State
    bool is_enabled = true;

    /// Declares one choice with your content. A click on it selects it. Call it once for each label:
    ///   for (std::size_t i = 0; i < configuration.labels.size(); ++i) {
    ///       configuration.choice(i, [=] { Text(configuration.labels[i]); });
    ///   }
    std::function<Chain(std::size_t index, NodeBuilder content)> choice;
};

/// Sets the look of each Picker inside the element: `Picker(...) | PickerStyle::Segments`. The nearest one wins.
class PickerStyle : public ControlStyle<PickerStyleConfiguration> {
public:
    using ControlStyle::ControlStyle;

    static PickerStyle const Menu;     // the default: a button that opens a list
    static PickerStyle const Segments; // all the choices side by side, for a few short ones
};

/// What a ProgressViewStyle can draw as a bar.
struct ProgressViewParts {
    NodeBuilder track;  // gets the width of the bar, and needs its own height
    NodeBuilder filled; // as high as the track. Without a fraction it moves, and then it can have no material and no control
    Shape shape = Rectangle{}; // cuts both parts
};

/// The state of a ProgressView.
struct ProgressViewStyleConfiguration {
    std::optional<double> fraction = {}; // from 0 to 1, or nothing if the length of the task is not known

    /// Declares a bar with these parts. A style that is not a bar does not need it.
    std::function<Chain(ProgressViewParts)> place_parts;
};

/// Sets the look of each ProgressView inside the element. The nearest one wins.
class ProgressViewStyle : public ControlStyle<ProgressViewStyleConfiguration> {
public:
    using ControlStyle::ControlStyle;

    static ProgressViewStyle const Bar; // the default
};

struct TabLabel {
    std::string text;
    std::string icon; // the same as for an Image, or empty
};

/// The state of a TabView.
struct TabViewStyleConfiguration {
    std::vector<TabLabel> tabs;
    std::optional<std::size_t> selected_index = {}; // nothing if no tab has the value of the State
    bool is_enabled = true;

    /// Declares one tab with your content. A click on it selects it. Call it once for each tab.
    std::function<Chain(std::size_t index, NodeBuilder content)> tab;

    /// Declares the pages, which take all the space that is left. Call it once:
    ///   Row([=] {
    ///       Column([=] { ... configuration.tab(i, ...); ... });
    ///       configuration.pages();
    ///   });
    std::function<Chain()> pages;
};

/// Sets the look of each TabView inside the element. The nearest one wins.
/// Another style starts the pages again, because it puts them into another place.
class TabViewStyle : public ControlStyle<TabViewStyleConfiguration> {
public:
    using ControlStyle::ControlStyle;

    static TabViewStyle const Top; // the default: icons with their labels above the pages
};

Chain operator|(Chain chain, ButtonStyle style);
Chain operator|(Chain chain, ToggleStyle style);
Chain operator|(Chain chain, SliderStyle style);
Chain operator|(Chain chain, PickerStyle style);
Chain operator|(Chain chain, ProgressViewStyle style);
Chain operator|(Chain chain, TabViewStyle style);

} // namespace composi::ui

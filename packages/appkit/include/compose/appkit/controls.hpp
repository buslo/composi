#pragma once

#include "compose/appkit/control_style.hpp" // IWYU pragma: export
#include "compose/layout/geometry.hpp"

#include "compose/composition/chain.hpp"
#include "compose/composition/node_builder.hpp"
#include "compose/reactive/state.hpp"

#include <chrono>
#include <concepts>
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

/// The controls, and the containers that arrange them in a form.
namespace compose::appkit {

/// Turns off each control, each input, and each OnClick inside the element: `Form(...) | Disabled{*saving}`.
/// `Disabled{false}` does not turn on an element inside a disabled one.
struct Disabled {
    bool disabled = true;
};
Chain operator|(Chain chain, Disabled disabled);

/// A label that reacts to a click: `Button("Save", save, ButtonStyle::Primary)`.
/// Without a style, it takes the nearest ButtonStyle around it, or ButtonStyle::Normal.
Chain Button(std::string label, std::function<void()> on_click, std::optional<ButtonStyle> style = {});

/// The same with your own content, side by side: `Button([] { Label("Add", "icons/plus.svg"); }, [=] { ... })`.
Chain Button(NodeBuilder label, std::function<void()> on_click, std::optional<ButtonStyle> style = {});

/// A text that opens an address in the browser, or in the app for its type: `Link("Help", "https://example.com")`.
Chain Link(std::string label, std::string url);

/// A thin line across a Column. Use `Divider(Axis::Vertical)` in a Row.
Chain Divider(layout::Axis axis = layout::Axis::Horizontal);

/// An icon with a title: `Label("Search", "icons/search.svg")`. The size of the icon follows the Font.
Chain Label(std::string title, std::string image_file);

/// A switch, or the look of the nearest ToggleStyle. It writes each click to `on`, and it shows each change of `on`.
Chain Toggle(State<bool> on);

/// The same with a label on its left. In a Section, the switch goes to the right edge.
Chain Toggle(std::string label, State<bool> on);

struct SliderOptions {
    double min = 0;
    double max = 1;
    std::optional<double> step = {}; // the distance between two values, from `min`. Without it, each value is possible, and an arrow key moves by 5 %
};

/// A slider. It writes to `value` during the drag, and it takes the offered width.
Chain Slider(State<double> value, SliderOptions options = {});

struct StepperOptions {
    double min = 0;
    double max = 100;
    double step = 1;
};

/// Two small arrows that change a number. It does not show the number:
///   LabeledContent("Copies", [=] { Text(std::to_string(std::lround(*copies))); Stepper(copies, {.min = 1}); });
Chain Stepper(State<double> value, StepperOptions options = {});

enum class DateParts { Date,
                       Time,
                       DateAndTime };

struct DatePickerOptions {
    DateParts parts = DateParts::Date;
    std::optional<std::chrono::sys_seconds> min = {};
    std::optional<std::chrono::sys_seconds> max = {};
};

/// A native input for a date. It shows the date in the time zone and in the language of the system.
Chain DatePicker(State<std::chrono::sys_seconds> date, DatePickerOptions options = {});

template <class T>
struct Choice {
    T value;
    std::string label;
};

enum class PickerStyle { Menu,       // a button that opens a list
                         Segments }; // all the choices side by side, for a few short ones

struct PickerOptions {
    PickerStyle style = PickerStyle::Menu;
};

namespace detail {
/// `selected` returns the index of the choice, or nothing if no choice has the value of the State.
Chain picker(std::vector<std::string> labels, std::function<std::optional<std::size_t>()> selected, std::function<void(std::size_t)> select, PickerOptions options);
Chain labeled(std::string label, std::function<void()> control);
} // namespace detail

/// A choice of one value from a list: `Picker(plan, {{Plan::Free, "Free"}, {Plan::Pro, "Pro"}})`.
template <std::equality_comparable T>
Chain Picker(State<T> value, std::type_identity_t<std::vector<Choice<T>>> choices, PickerOptions options = {}) {
    std::vector<std::string> labels;
    std::vector<T> values;
    for (Choice<T> &choice : choices) {
        labels.push_back(std::move(choice.label));
        values.push_back(std::move(choice.value));
    }
    auto const selected = [=]() -> std::optional<std::size_t> {
        T const current = *value;
        for (std::size_t i = 0; i < values.size(); ++i) {
            if (values[i] == current) {
                return i;
            }
        }
        return std::nullopt;
    };
    return detail::picker(std::move(labels), selected, [=](std::size_t index) { value = values[index]; }, options);
}

/// The same with a label on its left. In a Section, the picker goes to the right edge.
template <std::equality_comparable T>
Chain Picker(std::string label, State<T> value, std::type_identity_t<std::vector<Choice<T>>> choices, PickerOptions options = {}) {
    return detail::labeled(std::move(label), [=] { Picker(value, choices, options); });
}

/// A bar that shows how much of a task is done, from 0 to 1. It takes the offered width.
/// Without a value, the bar moves, because the length of the task is not known.
Chain ProgressView(std::optional<double> fraction = {});

enum class SpinnerSize { Small,    // fits next to a text
                         Regular }; // for an empty part of a window

/// A wheel that turns while the app waits: `if (*loading) { Spinner(); }`.
Chain Spinner(SpinnerSize size = SpinnerSize::Small);

/// A title on the left and its content on the right: `LabeledContent("Volume", [=] { Slider(volume); })`.
/// It takes the offered width. VoiceOver reads the title for a control in the content, and a TextField aligns its text to the right.
Chain LabeledContent(std::string title, NodeBuilder content);
Chain LabeledContent(std::string title, std::string value);

/// A box around related elements, which go below each other. It is as large as its content.
Chain GroupBox(NodeBuilder content);
Chain GroupBox(std::string title, NodeBuilder content);

/// A text, or your own content: `.header = "Sound"` or `.header = [=] { Text("Sound"); Spacer(); Button("Reset", reset); }`.
class SectionPart {
public:
    SectionPart() = default;
    SectionPart(std::string text);
    SectionPart(char const *text) : SectionPart(std::string(text)) {}
    template <std::invocable F>
    SectionPart(F content) : content_(std::move(content)) {}

    NodeBuilder const &content() const { return content_; }

private:
    NodeBuilder content_;
};

struct SectionOptions {
    SectionPart header = {}; // above the box, side by side, in a semibold font
    SectionPart footer = {}; // below the box, below each other, in a small gray font
};

/// A box with one row for each child, and a line between two rows. It takes the offered width.
Chain Section(NodeBuilder content);
Chain Section(std::string header, NodeBuilder content);
Chain Section(SectionOptions options, NodeBuilder content);

/// Puts sections below each other, with space around them:
///   Form([=] {
///       Section("Profile", [=] {
///           LabeledContent("Name", [=] { TextField(name); });
///           Toggle("Public", is_public);
///       });
///   });
/// It does not scroll. Put it into a Scroll if it can be higher than the window.
Chain Form(NodeBuilder content);

} // namespace compose::appkit

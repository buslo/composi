#pragma once

#include "composi/layout/geometry.hpp"
#include "composi/ui/control_style.hpp" // IWYU pragma: export
#include "composi/ui/text_or_content.hpp"

#include "composi/composition/chain.hpp"
#include "composi/composition/node_builder.hpp"
#include "composi/reactive/state.hpp"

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
namespace composi::ui {

/// Turns off each control, each input, and each OnClick inside the element: `Form(...) | Disabled{*saving}`.
/// `Disabled{false}` does not turn on an element inside a disabled one.
struct Disabled {
    bool disabled = true;
};
Chain operator|(Chain chain,
                Disabled disabled);

/// A label that reacts to a click: `Button("Save", save, ButtonStyle::Primary)`.
/// Without a style, it takes the nearest ButtonStyle around it, or ButtonStyle::Normal.
Chain Button(std::string label,
             std::function<void()> on_click,
             std::optional<ButtonStyle> style = {});

/// The same with your own content, side by side: `Button([] { Label("Add", "icons/plus.svg"); }, [=] { ... })`.
Chain Button(NodeBuilder label,
             std::function<void()> on_click,
             std::optional<ButtonStyle> style = {});

/// A text that opens an address in the browser, or in the app for its type: `Link("Help", "https://example.com")`.
Chain Link(std::string label,
           std::string url);

/// A thin line across a Column. Use `Divider(Axis::Vertical)` in a Row.
Chain Divider(layout::Axis axis = layout::Axis::Horizontal);

/// An icon with a title: `Label("Search", "icons/search.svg")`. The size of the icon follows the Font.
Chain Label(std::string title,
            std::string image_file);

/// A switch, or the look of the nearest ToggleStyle. It writes each click to `on`, and it shows each change of `on`.
Chain Toggle(State<bool> on);

/// The same with a label on its left. In a Section, the switch goes to the right edge.
Chain Toggle(std::string label,
             State<bool> on);

/// The range and the step of a Slider.
struct SliderOptions {
    double min = 0;
    double max = 1;
    std::optional<double> step = {}; // the distance between two values, from `min`. Without it, each value is possible, and an arrow key moves by 5 %
};

/// A slider. It writes to `value` during the drag, and it takes the offered width.
Chain Slider(State<double> value,
             SliderOptions options = {});

/// The range and the step of a Stepper.
struct StepperOptions {
    double min = 0;
    double max = 100;
    double step = 1;
};

/// Two small arrows that change a number. It does not show the number:
///   LabeledContent("Copies", [=] { Text(std::to_string(std::lround(*copies))); Stepper(copies, {.min = 1}); });
Chain Stepper(State<double> value,
              StepperOptions options = {});

/// The parts of a date that a DatePicker shows.
enum class DateParts {
    Date,
    Time,
    DateAndTime
};

/// The parts and the range of a DatePicker.
struct DatePickerOptions {
    DateParts parts = DateParts::Date;
    std::optional<std::chrono::sys_seconds> min = {};
    std::optional<std::chrono::sys_seconds> max = {};
};

/// A button with the date, which opens a calendar. It uses the time zone and the language of the system.
/// The arrow keys change the day. Another day keeps the time.
Chain DatePicker(State<std::chrono::sys_seconds> date,
                 DatePickerOptions options = {});

/// One item of a Picker: a value and its name.
template <class T>
struct Choice {
    T value;
    std::string label;
};

namespace detail {
/// `selected` returns the index of the choice, or nothing if no choice has the value of the State.
Chain picker(std::vector<std::string> labels,
             std::function<std::optional<std::size_t>()> selected,
             std::function<void(std::size_t)> select);
Chain labeled(std::string label,
              std::function<void()> control);
} // namespace detail

/// A choice of one value from a list: `Picker(plan, {{Plan::Free, "Free"}, {Plan::Pro, "Pro"}})`.
/// It is a button that opens a list. For a few short choices side by side, use `Picker(...) | PickerStyle::Segments`.
template <std::equality_comparable T>
Chain Picker(State<T> value,
             std::type_identity_t<std::vector<Choice<T>>> choices) {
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
    return detail::picker(
       std::move(labels),
       selected,
       [=](std::size_t index) {
           value = values[index];
       });
}

/// The same with a label on its left. In a Section, the picker goes to the right edge.
template <std::equality_comparable T>
Chain Picker(std::string label,
             State<T> value,
             std::type_identity_t<std::vector<Choice<T>>> choices) {
    return detail::labeled(std::move(label), [=] {
        Picker(value, choices);
    });
}

/// A bar that shows how much of a task is done, from 0 to 1. It takes the offered width.
/// Without a value, the bar moves, because the length of the task is not known.
Chain ProgressView(std::optional<double> fraction = {});

/// The size of a Spinner.
enum class SpinnerSize {
    Small, // fits next to a text
    Regular
}; // for an empty part of a window

/// A wheel that turns while the app waits: `if (*loading) { Spinner(); }`.
Chain Spinner(SpinnerSize size = SpinnerSize::Small);

/// A title on the left and its content on the right: `LabeledContent("Volume", [=] { Slider(volume); })`.
/// It takes the offered width. VoiceOver reads the title for a control in the content, and a TextField aligns its text to the right.
Chain LabeledContent(std::string title,
                     NodeBuilder content);
Chain LabeledContent(std::string title,
                     std::string value);

/// A box around related elements, which go below each other. It is as large as its content.
Chain GroupBox(NodeBuilder content);
Chain GroupBox(std::string title,
               NodeBuilder content);

/// The content above and below the box of a Section.
struct SectionOptions {
    TextOrContent header = {}; // above the box, side by side, in a semibold font
    TextOrContent footer = {}; // below the box, below each other, in a small gray font
};

/// A box with one row for each child, and a line between two rows. It takes the offered width.
Chain Section(NodeBuilder content);
Chain Section(std::string header,
              NodeBuilder content);
Chain Section(SectionOptions options,
              NodeBuilder content);

/// Puts sections below each other, with space around them:
///   Form([=] {
///       Section("Profile", [=] {
///           LabeledContent("Name", [=] { TextField(name); });
///           Toggle("Public", is_public);
///       });
///   });
/// It does not scroll. Put it into a Scroll if it can be higher than the window.
Chain Form(NodeBuilder content);

} // namespace composi::ui

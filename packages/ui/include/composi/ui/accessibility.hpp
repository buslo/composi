#pragma once

#include "composi/composition/chain.hpp"

#include <functional>
#include <optional>
#include <string>

/// What VoiceOver says about an element, and what it can do with it.
namespace composi::ui {

enum class Role { Group, // names its content, and keeps each element in it
                  Text,
                  Heading,
                  Image,
                  Button,
                  Link,
                  Toggle,
                  RadioButton,
                  Slider,
                  Stepper,
                  Splitter, // the line between two panes
                  Progress,
                  Spinner,
                  MenuButton, // opens a menu. With a value, it is a choice from a list
                  MenuItem,
                  ListItem }; // a row of a list that the user can select

/// Names an element: `Button([] { Image("x.svg"); }, close) | Accessibility{.label = "Close"}`.
/// The controls and the texts have a role already. Set a role only for your own control:
///   knob() | OnDrag{...} | Accessibility{.role = Role::Slider, .label = "Volume", .value = "40 %", .on_step = change};
/// With a role, the whole content is one element for VoiceOver. Role::Group is the exception.
/// A press does the same as a click on the first OnClick inside.
struct Accessibility {
    /// Without a role, the label and the hint go to each text, image, and control inside, and only `hidden` applies too.
    std::optional<Role> role = {};

    /// Without a label, an element with a role takes the texts inside it, or the title of its LabeledContent.
    std::string label = {};
    std::string value = {};
    std::string hint = {}; // a longer help text

    std::optional<bool> selected = {}; // the state of a Toggle and of a RadioButton, or the highlight of a MenuItem and of a ListItem
    std::optional<bool> expanded = {}; // for an element that opens something

    /// Changes the value by one step: 1 is up, and -1 is down.
    std::function<void(int)> on_step = {};

    /// Runs on a press, in place of a click on the first OnClick inside. For an element that takes its clicks with an OnDrag.
    std::function<void()> on_press = {};

    /// VoiceOver ignores the element and everything inside it. Use it for a decoration.
    bool hidden = false;
};
Chain operator|(Chain chain, Accessibility accessibility);

} // namespace composi::ui

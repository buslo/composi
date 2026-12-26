#pragma once

#include "composi/composition/chain.hpp"
#include "composi/composition/node_builder.hpp"
#include "composi/ui/animation.hpp"
#include "composi/ui/shape.hpp"
#include "composi/ui/toast.hpp"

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
    explicit ControlStyle(F body)
        : body_(std::move(body)) {}

    void operator()(Configuration const &configuration) const {
        body_(configuration);
    }

    /// A number for the lambda in the source code, so that a new style starts with a new State.
    std::size_t identity() const {
        return body_.target_type().hash_code();
    }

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
    std::vector<std::string> labels;                // one for each choice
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
    NodeBuilder track;         // gets the width of the bar, and needs its own height
    NodeBuilder filled;        // as high as the track. Without a fraction it moves, and then it can have no material and no control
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

/// The title and the icon of one tab.
struct TabLabel {
    std::function<Chain()> title; // declares the text or the content of the tab
    std::string icon;             // the same as for an Image, or empty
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

    static TabViewStyle const Top;      // the default: icons with their labels above the pages
    static TabViewStyle const Segments; // only the labels, side by side in one box, for a few short ones
    static TabViewStyle const Sidebar;  // a list at the left of the pages, for many tabs or long labels
};

/// The state of one row of a List.
struct ListStyleConfiguration {
    /// Declares the content of the row. Call it once.
    std::function<Chain()> row;
    bool is_selected = false;
    bool is_hovered = false;
    bool is_focused = false; // the List has the keys
    bool is_enabled = true;
};

/// Sets the look of the rows of each List inside the element. The nearest one wins. It runs one time for each row.
class ListStyle : public ControlStyle<ListStyleConfiguration> {
public:
    using ControlStyle::ControlStyle;

    static ListStyle const Plain; // the default: the selected row is in the accent color, or gray while the List does not have the focus
};

/// The state of one row of a Table, or of its header.
struct TableStyleConfiguration {
    /// Declares the cells in their columns. Call it once. Give the header and the rows the same space at the sides, because the columns must match.
    std::function<Chain()> cells;
    bool is_header = false;
    std::size_t index = 0; // of the row, for example for stripes
    bool is_selected = false;
    bool is_hovered = false;
    bool is_focused = false; // the Table has the keys
    bool is_enabled = true;
};

/// Sets the look of each Table inside the element. The nearest one wins. It runs one time for the header, and one time for each row.
class TableStyle : public ControlStyle<TableStyleConfiguration> {
public:
    using ControlStyle::ControlStyle;

    static TableStyle const Plain;   // the default: the same rows as ListStyle::Plain
    static TableStyle const Striped; // each second row has a gray background
};

/// The state of a SearchField.
struct SearchFieldStyleConfiguration {
    /// Declares the text input. Call it once.
    std::function<Chain()> input;

    /// Declares the button that removes the text, with your content. Escape works only while the button is there.
    std::function<Chain(NodeBuilder content)> clear_button;
    bool has_text = false;
    bool is_focused = false;
    bool is_enabled = true;
};

/// Sets the look of each SearchField inside the element. The nearest one wins.
class SearchFieldStyle : public ControlStyle<SearchFieldStyleConfiguration> {
public:
    using ControlStyle::ControlStyle;

    static SearchFieldStyle const Rounded; // the default: a gray box
};

/// The state of one toast.
struct ToastStyleConfiguration {
    /// Declares the message. Call it once.
    std::function<Chain()> text;
    ToastRole role = ToastRole::Normal;

    /// Declares the label of the action. Call it only with `has_action`, in the content of `action_button`.
    std::function<Chain()> action_label;
    bool has_action = false;

    /// Declares the button of the action, with your content. Call it only with `has_action`.
    std::function<Chain(NodeBuilder content)> action_button;

    /// Declares the button that closes the toast, with your content.
    std::function<Chain(NodeBuilder content)> close_button;
};

/// Sets the look of each toast of a ShowToasts inside the element: `screen() | ShowToasts{toasts} | my_toast_style`. The nearest one wins.
class ToastStyle : public ControlStyle<ToastStyleConfiguration> {
public:
    using ControlStyle::ControlStyle;

    static ToastStyle const Panel; // the default: a panel in the material of a popover
};

/// The state of one button of a Toolbar.
struct ToolbarStyleConfiguration {
    std::string title;
    std::function<Chain()> icon; // fills the space that it gets. Call it only with `has_icon`
    bool has_icon = false;
    bool is_active = false;
    bool is_hovered = false;
    bool is_pressed = false;
    bool is_enabled = true;
};

/// Sets the look of the buttons of each Toolbar inside the element, with the one of the "…" menu. The nearest one wins.
/// A button must keep its width when its state changes, because the Toolbar counts the buttons that fit.
class ToolbarStyle : public ControlStyle<ToolbarStyleConfiguration> {
public:
    using ControlStyle::ControlStyle;

    static ToolbarStyle const Plain; // the default: a gray background below the pointer
};

/// The state of one screen of a NavigationStack.
struct NavigationStyleConfiguration {
    /// Declares the NavigationTitle of the screen, or nothing. A Font, a Foreground, and a MaxLines on it apply to its texts.
    std::function<Chain()> title;

    /// The same for the title of the screen that the back button opens. It works as the content of `back_button`.
    std::function<Chain()> previous_title;

    bool has_title = false;
    bool has_previous_title = false;
    bool can_go_back = false;
    bool has_actions = false; // NavigationActions or a Toolbar
    bool has_search = false;

    /// Declares the back button with your content. The stack adds the click, the keys, and the label. Without a call, the keys do nothing.
    std::function<Chain(NodeBuilder content)> back_button;

    /// Declares the content of the NavigationActions in the screen, and then the buttons of its Toolbar.
    std::function<Chain()> actions;

    /// Declares the SearchField of the Searchable in the screen. Call it only with `has_search`.
    std::function<Chain()> search;

    /// Declares the screen, which takes all the space that is left. Call it once.
    std::function<Chain()> screen;
};

/// How two screens of a NavigationStack change places. It has one Transition for each screen and direction, and all run at the same time.
/// A NavigationStyle has one for the whole stack. A screen can have its own one, and the screen in front decides for a push and for a pop:
///   Form(...) | NavigationTitle{"New message"} | NavigationTransition::SlideUp;
/// A duration of 0 turns one part off. Two screens without a background are both visible where they overlap.
struct NavigationTransition {
    static constexpr AnimationOptions kSlide{.duration = 0.3};

    /// The screen in front: `enter` is where it comes from on a push, and `exit` is where it goes to on a pop.
    AsymmetricTransition top{
        .enter = {
            .opacity = 1,
            .offset_fraction = {1, 0},
            .animation = kSlide,
        },
        .exit = {
            .opacity = 1,
            .offset_fraction = {1, 0},
            .animation = kSlide,
        },
    };

    /// The screen below it: `exit` is where it goes to on a push, and `enter` is where it comes from on a pop.
    AsymmetricTransition below{
        .enter = {
            .opacity = 1,
            .offset_fraction = {-1, 0},
            .animation = kSlide,
        },
        .exit = {
            .opacity = 1,
            .offset_fraction = {-1, 0},
            .animation = kSlide,
        },
    };

    bool operator==(NavigationTransition const &) const = default;

    static NavigationTransition const Slide;   // the default: both screens slide sideways, over the whole width
    static NavigationTransition const SlideUp; // the screen in front comes from the bottom, and the one below it fades
    static NavigationTransition const Fade;    // one screen fades into the other
    static NavigationTransition const None;    // the screen changes at once
};

inline constexpr NavigationTransition NavigationTransition::Slide{};
inline constexpr NavigationTransition NavigationTransition::SlideUp{
    .top = {
        .enter = {
            .opacity = 1,
            .offset_fraction = {0, 1},
            .animation = kSlide,
        },
        .exit = {
            .opacity = 1,
            .offset_fraction = {0, 1},
            .animation = kSlide,
        },
    },
    // Only while the other screen covers less than a half, because both have no background.
    .below = {
        .enter = {.animation = {
                      .duration = 0.15,
                      .delay = 0.15,
                  }},
        .exit = {.animation = {.duration = 0.15}},
    },
};
inline constexpr NavigationTransition NavigationTransition::Fade{
    .top = {},
    .below = {},
};
inline constexpr NavigationTransition NavigationTransition::None{
    .top = {
        .enter = {.animation = {.duration = 0}},
        .exit = {.animation = {.duration = 0}},
    },
    .below = {
        .enter = {.animation = {.duration = 0}},
        .exit = {.animation = {.duration = 0}},
    },
};

/// Sets the look of each NavigationStack inside the element. The nearest one wins. It runs once for each screen, so a screen has its own bar.
/// `with()` changes the motion of a style: `NavigationStyle::Bar.with(NavigationTransition::Fade)`.
class NavigationStyle : public ControlStyle<NavigationStyleConfiguration> {
public:
    using ControlStyle::ControlStyle;

    static NavigationStyle const Bar;        // the default: a bar above the screen. A first screen without a title and actions has none
    static NavigationStyle const LargeTitle; // the title is below the bar, and the back button has the title of the screen before

    /// The same look, with another motion.
    NavigationStyle with(NavigationTransition transition) const {
        NavigationStyle copy = *this;
        copy.transition_ = transition;
        return copy;
    }

    /// Only the screen in front moves: with `enter` on a push, and with `exit` on a pop. The one below it changes at once.
    NavigationStyle with(AsymmetricTransition top) const {
        return with(NavigationTransition{
            .top = top,
            .below = NavigationTransition::None.below,
        });
    }
    NavigationStyle with(Transition top) const {
        return with(AsymmetricTransition{top, top});
    }

    NavigationTransition const &transition() const {
        return transition_;
    }

private:
    NavigationTransition transition_;
};

Chain operator|(Chain chain,
                ButtonStyle style);
Chain operator|(Chain chain,
                ToggleStyle style);
Chain operator|(Chain chain,
                SliderStyle style);
Chain operator|(Chain chain,
                PickerStyle style);
Chain operator|(Chain chain,
                ProgressViewStyle style);
Chain operator|(Chain chain,
                TabViewStyle style);
Chain operator|(Chain chain,
                ListStyle style);
Chain operator|(Chain chain,
                TableStyle style);
Chain operator|(Chain chain,
                SearchFieldStyle style);
Chain operator|(Chain chain,
                ToastStyle style);
Chain operator|(Chain chain,
                ToolbarStyle style);
Chain operator|(Chain chain,
                NavigationStyle style);

} // namespace composi::ui

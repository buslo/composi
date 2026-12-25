#include "styles.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/reactive/state.hpp"

#include <cstddef>

namespace controls {

ButtonStyle const pill_button_style{[](ButtonStyleConfiguration const &configuration) {
    State hovered{false};
    double const strength = configuration.is_pressed ? 0.5 : *hovered ? 0.35
                                                                      : 0.2;
    configuration.label()
       | Font{.weight = Weight::Medium}
       | Padding{14, 5}
       | Background{[=] {
             Fill(
                Capsule{},
                Color{
                    0.45,
                    0.35,
                    0.95,
                    strength,
                },
                Border{{0.45, 0.35, 0.95}});
         }}
       | Opacity{configuration.is_enabled ? 1 : 0.4}
       | Hovered{hovered};
}};

ToggleStyle const checkbox_toggle_style{[](ToggleStyleConfiguration const &configuration) {
    Text(configuration.is_on ? "✓" : "")
       | Font{
           .size = 12,
           .weight = Weight::Bold,
       }
       | Foreground{Color{1, 1, 1}}
       | Frame{18, 18}
       | Background{[=] {
             Fill(
                RoundedRectangle{5},
                configuration.is_on ? Color{0.45, 0.35, 0.95} : Color{0.5, 0.5, 0.5, 0.2},
                Border{{0.5, 0.5, 0.5, 0.5}});
         }}
       | Animated{configuration.is_on}
       | Opacity{configuration.is_enabled ? configuration.is_pressed ? 0.6 : 1 : 0.4};
}};

SliderStyle const thick_slider_style{[](SliderStyleConfiguration const &configuration) {
    double const size = configuration.is_dragging ? 22 : 18;
    configuration.place_parts({
        .track = [] {
            Fill(Capsule{}, Color{0.5, 0.5, 0.5, 0.3}) | Frame{.height = 10};
        },
        .filled = [] {
            Fill(Capsule{}, Color{0.45, 0.35, 0.95});
        },
        .knob = [=] {
            Fill(
               Circle{},
               Color{1, 1, 1},
               Border{{0.45, 0.35, 0.95}, 3})
               | Frame{size, size}
               | Frame{22, 22};
        },
    }) | Opacity{configuration.is_enabled ? 1 : 0.4};
}};

PickerStyle const radio_picker_style{[](PickerStyleConfiguration const &configuration) {
    Row({.spacing = 12}, [=] {
        for (std::size_t i = 0; i < configuration.labels.size(); ++i) {
            bool const selected = configuration.selected_index == i;
            configuration.choice(i, [=] {
                Row({.spacing = 6}, [=] {
                    Fill(
                       Circle{},
                       Color{0, 0, 0, 0},
                       selected ? Border{{0.45, 0.35, 0.95}, 5} : Border{{0.5, 0.5, 0.5}, 1.5})
                       | Frame{16, 16};
                    Text(configuration.labels[i]);
                });
            });
        }
    });
}};

ProgressViewStyle const block_progress_view_style{[](ProgressViewStyleConfiguration const &configuration) {
    configuration.place_parts({
        .track = [] {
            Fill(Rectangle{}, Color{0.5, 0.5, 0.5, 0.3}) | Frame{.height = 12};
        },
        .filled = [] {
            Fill(Rectangle{}, Color{0.45, 0.35, 0.95});
        },
        .shape = RoundedRectangle{4},
    });
}};

} // namespace controls

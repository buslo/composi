// All the controls in one window. Run it with `pnpm example:controls`.
#include "compose/appkit/run.hpp"
#include "compose/appkit/widgets.hpp"

#include "compose/composition/component.hpp"
#include "compose/reactive/state.hpp"

#include "assets.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <optional>
#include <string>

using namespace compose;
using namespace compose::appkit;

namespace {

enum class Plan { Free,
                  Pro,
                  Team };

enum class Quality { Low,
                     High };

/// The number of a control, with a fixed width so that the control does not move.
void number(double value) {
    Text(std::to_string(std::lround(value)))
       | Frame{.width = 28, .align = {Align::End, Align::Center}};
}

Component const password_sheet([](State<bool> open) {
    State password{""};

    Form([=] {
        Section({.header = "New password", .footer = "Use 8 characters or more."}, [=] {
            LabeledContent("Password", [=] {
                SecureField(password, {.placeholder = "Required"});
            });
        });
        Row({.spacing = 8}, [=] {
            Spacer();
            Button("Cancel", [=] { open = false; })
               | Shortcut{.key = kEscapeKey, .command = false};
            Button("Save", [=] { open = false; }, ButtonStyle::Primary) | Shortcut{.key = kReturnKey, .command = false} | Disabled{(*password).size() < 8};
        });
    }) | Frame{.width = 340};
});

/// A button with its own look. The library keeps the click, the keys, and the role for VoiceOver.
ButtonStyle const pill_button_style{[](ButtonStyleConfiguration const &configuration) {
    State hovered{false};
    double const strength = configuration.is_pressed ? 0.5 : *hovered ? 0.35
                                                          : 0.2;
    configuration.label()
       | Font{.weight = Weight::Medium}
       | Padding{14, 5}
       | Background{[=] {
             Fill(Capsule{}, Color{0.45, 0.35, 0.95, strength}, Border{{0.45, 0.35, 0.95}});
         }}
       | Opacity{configuration.is_enabled ? 1 : 0.4}
       | Hovered{hovered};
}};

ToggleStyle const checkbox_toggle_style{[](ToggleStyleConfiguration const &configuration) {
    Text(configuration.is_on ? "✓" : "")
       | Font{.size = 12, .weight = Weight::Bold}
       | Foreground{Color{1, 1, 1}}
       | Frame{18, 18}
       | Background{[=] {
             Fill(RoundedRectangle{5}, configuration.is_on ? Color{0.45, 0.35, 0.95} : Color{0.5, 0.5, 0.5, 0.2}, Border{{0.5, 0.5, 0.5, 0.5}});
         }}
       | Animated{configuration.is_on}
       | Opacity{configuration.is_enabled ? configuration.is_pressed ? 0.6 : 1 : 0.4};
}};

SliderStyle const thick_slider_style{[](SliderStyleConfiguration const &configuration) {
    double const size = configuration.is_dragging ? 22 : 18;
    configuration.place_parts({
        .track = [] { Fill(Capsule{}, Color{0.5, 0.5, 0.5, 0.3}) | Frame{.height = 10}; },
        .filled = [] { Fill(Capsule{}, Color{0.45, 0.35, 0.95}); },
        .knob = [=] { Fill(Circle{}, Color{1, 1, 1}, Border{{0.45, 0.35, 0.95}, 3}) | Frame{size, size} | Frame{22, 22}; },
    }) | Opacity{configuration.is_enabled ? 1 : 0.4};
}};

PickerStyle const radio_picker_style{[](PickerStyleConfiguration const &configuration) {
    Row({.spacing = 12}, [=] {
        for (std::size_t i = 0; i < configuration.labels.size(); ++i) {
            bool const selected = configuration.selected_index == i;
            configuration.choice(i, [=] {
                Row({.spacing = 6}, [=] {
                    Fill(Circle{}, Color{0, 0, 0, 0}, selected ? Border{{0.45, 0.35, 0.95}, 5} : Border{{0.5, 0.5, 0.5}, 1.5})
                       | Frame{16, 16};
                    Text(configuration.labels[i]);
                });
            });
        }
    });
}};

ProgressViewStyle const block_progress_view_style{[](ProgressViewStyleConfiguration const &configuration) {
    configuration.place_parts({
        .track = [] { Fill(Rectangle{}, Color{0.5, 0.5, 0.5, 0.3}) | Frame{.height = 12}; },
        .filled = [] { Fill(Rectangle{}, Color{0.45, 0.35, 0.95}); },
        .shape = RoundedRectangle{4},
    });
}};

/// A control that is made only of our own primitives: drag it, or use the arrow keys.
Component const color_strip([](State<double> hue) {
    State focused{false};

    Row([=] {
        for (int i = 0; i < 12; ++i) {
            double const place = i / 11.0;
            bool const selected = std::lround(*hue * 11) == i;
            Fill(Rectangle{}, Color{place, 0.45, 1 - place, selected ? 1 : 0.35});
        }
    }) | Frame{.width = 180, .height = 20}
       | Clip{RoundedRectangle{5}}
       | Overlay{[=] {
             if (*focused) {
                 Fill(RoundedRectangle{5}, Color{0, 0, 0, 0}, Border{{0.3, 0.6, 1}, 2});
             }
         }}
       | OnDrag{[=](Drag const &drag) {
             hue = std::clamp(drag.at.x / drag.size.width, 0.0, 1.0);
         }}
       | OnKey{[=](KeyPress const &press) {
             int const step = press.key == kRightKey ? 1 : press.key == kLeftKey ? -1
                                                                                 : 0;
             hue = std::clamp(*hue + step / 11.0, 0.0, 1.0);
             return step != 0;
         }}
       | Focused{focused};
});

Component const settings([](State<bool> locked) {
    State name{""};
    State plan{Plan::Free};
    State birthday{std::chrono::sys_seconds{std::chrono::sys_days{std::chrono::year{2000} / 1 / 15}}};
    State microphone{true};
    State volume{40.0};
    State quality{Quality::High};
    State copies{1.0};
    State hue{0.5};
    State loading{false};
    State info{false};
    State password{false};
    State ask{false};

    Form([=] {
        Section("Profile", [=] {
            LabeledContent("Name", [=] {
                TextField(name, {.placeholder = "Your name"});
            });
            LabeledContent("Birthday", [=] {
                DatePicker(birthday);
            });
            Picker("Plan", plan, {{Plan::Free, "Free"}, {Plan::Pro, "Pro"}, {Plan::Team, "Team"}});
            LabeledContent("Color", [=] {
                color_strip(hue);
            });
            LabeledContent("Password", [=] {
                Button("Change…", [=] { password = true; })
                   | Sheet{password, [=] { password_sheet(password); }};
            });
        }) | Disabled{*locked};

        Section({
                    .header = [=] {
                        Text("Sound");
                        Spacer();
                        Button("Reset", [=] { volume = 40; })
                           | Tooltip{"Sets the volume to 40"}; },
                    .footer = [] {
                        Text("The volume changes in steps of 5.");
                        Link("More about sound", "https://support.apple.com/guide/mac-help/mchlp2256/mac"); },
                },
                [=] {
                    Toggle("Microphone", microphone);
                    if (*microphone) {
                        LabeledContent("Volume", [=] {
                            Slider(volume, {.max = 100, .step = 5});
                            number(*volume);
                        }) | Transition{};
                    }
                    Picker("Quality", quality, {{Quality::Low, "Low"}, {Quality::High, "High"}}) | PickerStyle::Segments;
                    LabeledContent("Copies", [=] {
                        number(*copies);
                        Stepper(copies, {.min = 1, .max = 10});
                    });
                });

        Section("Custom styles", [=] {
            Toggle("Microphone", microphone);
            LabeledContent("Volume", [=] { Slider(volume, {.max = 100, .step = 5}); });
            Picker("Quality", quality, {{Quality::Low, "Low"}, {Quality::High, "High"}});
            LabeledContent("Progress", [=] { ProgressView(*loading ? std::nullopt : std::optional(*volume / 100)); });
            LabeledContent("Presets", [=] {
                Button("Quiet", [=] { volume = 10; });
                Button("Loud", [=] { volume = 90; });
            });
        }) | pill_button_style
           | checkbox_toggle_style
           | thick_slider_style
           | radio_picker_style
           | block_progress_view_style
           | Disabled{*locked};

        GroupBox("Download", [=] {
            Label("The search index", assets::icons::search);
            ProgressView(*loading ? std::nullopt : std::optional(*volume / 100))
               | Frame{.width = 340};
            Row({.spacing = 8}, [=] {
                Button(*loading ? "Stop" : "Start", [=] { loading = !*loading; }, ButtonStyle::Primary);
                Button("Info", [=] { info = true; })
                   | Popover{info, [] {
                                 Text("The index makes the search faster.") | Padding{16};
                             }};
                Menu("More", [=] {
                    MenuItem("Microphone", [=] { microphone = !*microphone; }, {.checked = *microphone});
                    MenuDivider();
                    MenuItem("Delete…", [=] { ask = true; });
                });
                Button("Delete", [=] { ask = true; }, ButtonStyle::Destructive) | Alert{
                    .open = ask,
                    .title = "Delete the index?",
                    .message = "The next search will be slow.",
                    .buttons = {{"Delete", [=] { loading = false; }, AlertRole::Destructive}, {"Cancel", {}, AlertRole::Cancel}},
                };
                if (*loading) {
                    Spinner() | Transition{.scale = 0.5};
                }
            });
        }) | ContextMenu{[=] {
            MenuItem(*loading ? "Stop" : "Start", [=] { loading = !*loading; });
        }};
    }) | Animated{*microphone}; // the rows and the sections below the volume move too
});

} // namespace

int main() {
    return run([] {
        State locked{false};

        MenuBar([=] {
            SubMenu("Profile",
                    [=] {
                        MenuItem("Locked",
                                 [=] {
                                     locked = !*locked;
                                 },
                                 {
                                     .shortcut = Shortcut{"l"},
                                     .checked = *locked,
                                 });
                    });
        });

        Window({
                   .title = "Controls",
                   .width = 460,
                   .height = 720,
                   .min_width = 420,
               },
               [=] {
                   Scroll([=] {
                       settings(locked);
                   });
               });
    });
}

#include "screens/settings.hpp"

#include "assets.hpp"
#include "components/color_strip.hpp"
#include "screens/password_sheet.hpp"
#include "styles.hpp"

#include "composi/query/mutation.hpp"
#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/remember.hpp"
#include "composi/reactive/state.hpp"

#include <chrono>
#include <cmath>
#include <optional>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <thread>

namespace controls {

namespace {

enum class Plan {
    Free,
    Pro,
    Team
};

enum class Quality {
    Low,
    High
};

struct Profile {
    std::string name = "Ada";
    std::string mail = "ada@example.com";
    std::chrono::sys_seconds birthday{std::chrono::sys_days{std::chrono::year{2000} / 1 / 15}};
    Plan plan = Plan::Free;
    bool operator==(Profile const &) const = default;
};

/// Saves the profile on a server that needs one second. It refuses one address, to show what the form does with an error.
struct SaveProfile {
    static void run(NoServer &,
                    Profile const &profile,
                    std::stop_token) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
        if (profile.mail == "taken@example.com") {
            throw std::runtime_error("Another person has this address");
        }
    }
};

/// The number of a control, with a fixed width so that the control does not move.
void number(double value) {
    Text(std::to_string(std::lround(value)))
       | Frame{
           .width = 28,
           .align = {Align::End, Align::Center},
       };
}

} // namespace

Component const settings([](State<bool> locked) {
    State profile{Profile{}};
    UndoHistory const history;
    Mutation<SaveProfile> const save;
    Draft const draft = remember([=] {
        return Draft{
            profile,
            {
                .rules = {
                    {&Profile::name, not_empty("Enter a name")},
                    {&Profile::mail, contains("@", "This is not a mail address")},
                },
                .on_save = [=](Profile const &next, DraftDone const &done) {
                    save(
                       next,
                       {
                           .on_success = [=] {
                               history.run(
                                  "Edit Profile",
                                  {profile},
                                  [=] {
                                      profile = next;
                                  });
                               done(nullptr);
                           },
                           .on_error = [=](Failure const &failure) {
                               done(failure.error());
                           },
                       });
                },
            },
        };
    });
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
                TextField(draft.field(&Profile::name), {.placeholder = "Your name"})
                   | DraftField{draft, &Profile::name};
            });
            LabeledContent("Mail", [=] {
                TextField(draft.field(&Profile::mail), {.placeholder = "you@example.com"})
                   | DraftField{draft, &Profile::mail};
            });
            LabeledContent("Birthday", [=] {
                DatePicker(draft.field(&Profile::birthday));
            });
            Picker(
               "Plan",
               draft.field(&Profile::plan),
               {
                   {Plan::Free, "Free"},
                   {Plan::Pro, "Pro"},
                   {Plan::Team, "Team"},
               });
            LabeledContent("Color", [=] {
                color_strip(hue);
            });
            LabeledContent("Password", [=] {
                Button("Change…", [=] {
                    password = true;
                }) | Sheet{password, [=] {
                               password_sheet(password);
                           }};
            });
            Row({.spacing = 8}, [=] {
                std::string const error = draft.error();
                Text(draft.is_saving() ? "Saves…" : !error.empty()    ? error
                                                 : draft.is_changed() ? "Not saved"
                                                                      : "Saved")
                   | Foreground{Color{0.5, 0.5, 0.5}};
                Spacer();
                Button("Cancel", draft.reset)
                   | Disabled{!draft.is_changed() || draft.is_saving()};
                Button(
                   "Save",
                   draft.save,
                   ButtonStyle::Primary)
                   | Shortcut{"s"}
                   | Disabled{!draft.is_changed() || draft.is_saving()};
            });
        }) | Disabled{*locked};

        Section(
           {
               .header = [=] {
                   Text("Sound");
                   Spacer();
                   Button("Reset", [=] {
                       volume = 40;
                   }) | Tooltip{"Sets the volume to 40"};
               },
               .footer = [] {
                   Text("The volume changes in steps of 5.");
                   Link(
                      "More about sound",
                      "https://support.apple.com/guide/mac-help/mchlp2256/mac");
               },
           },
           [=] {
               Toggle("Microphone", microphone);
               if (*microphone) {
                   LabeledContent("Volume", [=] {
                       Slider(
                          volume,
                          {
                              .max = 100,
                              .step = 5,
                          });
                       number(*volume);
                   }) | Transition{};
               }
               Picker(
                  "Quality",
                  quality,
                  {
                      {Quality::Low, "Low"},
                      {Quality::High, "High"},
                  })
                  | PickerStyle::Segments;
               LabeledContent("Copies", [=] {
                   number(*copies);
                   Stepper(
                      copies,
                      {
                          .min = 1,
                          .max = 10,
                      });
               });
           });

        Section("Custom styles", [=] {
            Toggle("Microphone", microphone);
            LabeledContent("Volume", [=] {
                Slider(
                   volume,
                   {
                       .max = 100,
                       .step = 5,
                   });
            });
            Picker(
               "Quality",
               quality,
               {
                   {Quality::Low, "Low"},
                   {Quality::High, "High"},
               });
            LabeledContent("Progress", [=] {
                ProgressView(*loading ? std::nullopt : std::optional(*volume / 100));
            });
            LabeledContent("Presets", [=] {
                Button("Quiet", [=] {
                    volume = 10;
                });
                Button("Loud", [=] {
                    volume = 90;
                });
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
                Button(
                   *loading ? "Stop" : "Start",
                   [=] {
                       loading = !*loading;
                   },
                   ButtonStyle::Primary);
                Button("Info", [=] {
                    info = true;
                }) | Popover{info, [] {
                                 Text("The index makes the search faster.") | Padding{16};
                             }};
                Menu("More", [=] {
                    MenuItem(
                       "Microphone",
                       [=] {
                           microphone = !*microphone;
                       },
                       {.checked = *microphone});
                    MenuDivider();
                    MenuItem("Delete…", [=] {
                        ask = true;
                    });
                });
                Button(
                   "Delete",
                   [=] {
                       ask = true;
                   },
                   ButtonStyle::Destructive)
                   | Alert{
                       .open = ask,
                       .title = "Delete the index?",
                       .message = "The next search will be slow.",
                       .buttons = {
                           {
                               "Delete",
                               [=] {
                                   loading = false;
                               },
                               AlertRole::Destructive,
                           },
                           {
                               "Cancel",
                               {},
                               AlertRole::Cancel,
                           },
                       },
                   };
                if (*loading) {
                    Spinner() | Transition{.scale = 0.5};
                }
            });
        }) | ContextMenu{[=] {
            MenuItem(*loading ? "Stop" : "Start", [=] {
                loading = !*loading;
            });
        }};
    }) | Animated{*microphone} // the rows and the sections below the volume move too
       | Undoable{history};
});

} // namespace controls

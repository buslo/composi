#include "style.hpp"

#include "assets.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/reactive/state.hpp"

#include <string>

namespace notes {

Theme const kLight{};
Theme const kDark{
    {foreground::ink, rgb(0xe4e9f5)},
    {foreground::muted, rgb(0x929cb5)},
    {foreground::on_ink, rgb(0x191d2a)},
    {foreground::star, rgb(0xf0bb4b)},
    {background::desk, rgb(0x11141d)},
    {background::page, rgb(0x191d2a)},
    {background::card, rgb(0x222738)},
    {background::line, rgb(0x2f364b)},
    {background::selected, rgb(0x282e42)},
    {background::hovered, rgb(0xe4e9f5, 0.07)},
    {folders::ideas, rgb(0xb39bf5)},
    {folders::recipes, rgb(0xf58d80)},
    {folders::trips, rgb(0x5fcdbf)},
};

Chain page_edge() {
    return Fill(Rectangle{}, background::line) | Frame{.height = 1};
}

NavigationStyle const notebook_style{[](NavigationStyleConfiguration const &configuration) {
    State hovered{false};
    bool const has_bar = configuration.can_go_back || configuration.has_actions;

    Column([=] {
        if (has_bar) {
            page_edge();
            Box([=] {
                if (configuration.can_go_back) {
                    configuration.title()
                       | Font{
                           .size = 14,
                           .weight = Weight::Semibold,
                       }
                       | MaxLines{1}
                       | Padding{110, 0}; // the space of the buttons
                }
                Row([=] {
                    if (configuration.can_go_back) {
                        configuration.back_button([=] {
                            Row({.spacing = 3}, [=] {
                                Image(assets::icons::chevron_left) | Frame{16, 16};
                                (configuration.has_previous_title ? configuration.previous_title() : Text("Back"))
                                   | Font{.weight = Weight::Medium}
                                   | MaxLines{1}
                                   | Frame{.max_width = 80};
                            }) | Padding{6, 5, 10, 5}
                               | Background{[=] {
                                     if (*hovered) {
                                         Fill(Capsule{}, background::hovered);
                                     }
                                 }}
                               | Hovered{hovered};
                        });
                    } else {
                        configuration.title()
                           | Font{
                               .size = 24,
                               .weight = Weight::Bold,
                           }
                           | MaxLines{1}
                           | Padding{8, 0};
                    }
                    Spacer();
                    configuration.actions();
                }) | Padding{12, 0};
            }) | Frame{
                .width = kInfinity,
                .height = 56,
            };
        }
        if (configuration.has_search) {
            configuration.search() | Padding{20, 0, 20, 12};
        }
        configuration.screen();
    }) | Background{has_bar ? background::page : background::desk};
}};

ListStyle const sidebar_rows{[](ListStyleConfiguration const &configuration) {
    configuration.row()
       | Font{.weight = configuration.is_selected ? Weight::Semibold : Weight::Medium}
       | Padding{10, 8}
       | Background{[=] {
             if (configuration.is_selected || configuration.is_hovered) {
                 Fill(
                    RoundedRectangle{9},
                    configuration.is_selected ? background::selected : background::hovered);
             }
         }};
}};

ListStyle const card_rows{[](ListStyleConfiguration const &configuration) {
    ColorKey const &line = configuration.is_selected ? foreground::ink : configuration.is_hovered ? foreground::muted
                                                                                                  : background::line;
    configuration.row()
       | Padding{16, 13}
       | Background{[&line] {
             Fill(
                RoundedRectangle{12},
                background::card,
                Border{line});
         }};
}};

ToolbarStyle const notebook_toolbar{[](ToolbarStyleConfiguration const &configuration) {
    configuration.icon()
       | Frame{17, 17}
       | Foreground{configuration.is_active ? foreground::star : foreground::muted}
       | Frame{32, 30}
       | Background{[=] {
             if (configuration.is_hovered) {
                 Fill(RoundedRectangle{8}, background::hovered);
             }
         }}
       | Opacity{!configuration.is_enabled ? 0.4 : configuration.is_pressed ? 0.6
                                                                            : 1};
}};

SearchFieldStyle const notebook_search{[](SearchFieldStyleConfiguration const &configuration) {
    Row({.spacing = 8}, [=] {
        configuration.input();
        if (configuration.has_text) {
            configuration.clear_button([] {
                Text("Clear")
                   | Font{.size = 12}
                   | Foreground{foreground::muted};
            });
        }
    }) | Padding{14, 7}
       | Background{[=] {
             Fill(
                Capsule{},
                background::card,
                Border{configuration.is_focused ? foreground::muted : background::line});
         }};
}};

ButtonStyle const ink_button{[](ButtonStyleConfiguration const &configuration) {
    configuration.label()
       | Font{.weight = Weight::Semibold}
       | Foreground{foreground::on_ink}
       | Padding{14, 6}
       | Background{[] {
             Fill(Capsule{}, foreground::ink);
         }}
       | Opacity{!configuration.is_enabled ? 0.35 : configuration.is_pressed ? 0.7
                                                                             : 1};
}};

} // namespace notes

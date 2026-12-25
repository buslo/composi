#include "components/member_list.hpp"

#include "assets.hpp"
#include "components/avatar.hpp"
#include "components/icon.hpp"
#include "model.hpp"
#include "theme.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace chat {

namespace {

Component const member_row([](std::size_t person) {
    Person const &who = people[person];
    State hovered{false};
    bool const online = who.status != kOffline;

    Row({.spacing = 10}, [=] {
        avatar(
           person,
           32,
           background::panel);
        Column({.align = Align::Start}, [=] {
            Text(who.name)
               | Font{
                   .size = 14,
                   .weight = Weight::Medium,
               }
               | Foreground{online ? ColorStyle(who.color) : foreground::muted};
            if (!who.activity.empty()) {
                Text(who.activity)
                   | Font{.size = 11}
                   | MaxLines{1}
                   | Foreground{foreground::muted};
            }
        });
    }) | kLeft
       | Padding{8, 4}
       | Background{[=] {
             if (*hovered) {
                 Fill(RoundedRectangle{4}, background::hovered);
             }
         }}
       | Hovered{hovered};
});

} // namespace

Component const member_list([] {
    State search{""};
    std::string const wanted = *search;

    auto const group = [=](std::string const &name, bool online) {
        std::vector<std::size_t> found;
        for (std::size_t i = 0; i < people.size(); ++i) {
            if ((people[i].status != kOffline) == online && people[i].name.contains(wanted)) {
                found.push_back(i);
            }
        }
        Text(name + " — " + std::to_string(found.size()))
           | Font{
               .size = 11,
               .weight = Weight::Semibold,
           }
           | Foreground{foreground::muted}
           | kLeft
           | Padding{8, 12, 8, 4};
        for (std::size_t const person : found) {
            Keyed(
               person,
               member_row,
               person);
        }
    };

    Column([=] {
        bool const has_buttons = window_metrics.current().buttons.width_at(Align::End) > 0; // they need the top row
        if (has_buttons) {
            WindowDragBox({.window_buttons = std::nullopt})
               | Frame{.height = 48};
        }
        Row({.spacing = 6}, [=] {
            icon(assets::icons::search, 14)
               | Foreground{foreground::muted};
            TextField(search, {.placeholder = "Find a member"});
        }) | Padding{8, 5}
           | Background{[] {
                 Fill(RoundedRectangle{4}, background::rail);
             }}
           | Padding{
               12,
               has_buttons ? 0.0 : 12.0,
               12,
               0,
           };
        Scroll([=] {
            Column([=] {
                group("ONLINE", true);
                group("OFFLINE", false);
            }) | Padding{8};
        });
    }) | Frame{.width = 220}
       | Background{background::sidebar};
});

} // namespace chat

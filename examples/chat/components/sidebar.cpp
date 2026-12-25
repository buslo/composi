#include "components/sidebar.hpp"

#include "assets.hpp"
#include "components/avatar.hpp"
#include "components/badge.hpp"
#include "components/icon.hpp"
#include "theme.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"

#include <optional>

namespace chat {

namespace {

Component const channel_row([](ChannelPtr channel,
                               State<ChannelPtr> open) {
    State hovered{false};
    bool const selected = *open == channel;
    int const unread = *channel->unread;

    Row({.spacing = 6}, [=] {
        icon(assets::icons::hash, 16)
           | Foreground{foreground::muted};
        Text(channel->name)
           | Font{.weight = unread > 0 ? Weight::Semibold : Weight::Medium}
           | Foreground{selected || unread > 0 ? foreground::strong : foreground::muted}
           | MaxLines{1};
        Spacer();
        if (unread > 0) {
            badge(unread);
        }
    }) | Padding{8, 6}
       | Background{[=] {
             if (selected || *hovered) {
                 Fill(RoundedRectangle{4}, selected ? background::selected : background::hovered);
             }
         }}
       | OnClick{[=] {
             channel->unread = 0;
             open = channel;
         }}
       | Hovered{hovered};
});

Component const section_list([](Section section,
                                State<ChannelPtr> open) {
    State folded{false};

    Column({.spacing = 2}, [=] {
        Row({.spacing = 4}, [=] {
            icon(*folded ? assets::icons::chevron_right : assets::icons::chevron_down, 12);
            Text(section.name)
               | Font{
                   .size = 11,
                   .weight = Weight::Semibold,
               };
        }) | Foreground{foreground::muted}
           | kLeft
           | Padding{4, 4}
           | OnClick{[=] {
                 folded = !*folded;
             }};
        for (ChannelPtr const &channel : section.channels) {
            // A folded section still shows the open channel and the unread ones.
            if (!*folded || *open == channel || *channel->unread > 0) {
                Keyed(
                   channel->name,
                   channel_row,
                   channel,
                   open);
            }
        }
    });
});

Component const user_panel([] {
    State muted{false};

    Row({.spacing = 8}, [=] {
        avatar(
           0,
           32,
           background::panel);
        Column({.align = Align::Start}, [] {
            Text(people[0].name)
               | Font{.weight = Weight::Semibold};
            Text(people[0].activity)
               | Font{.size = 11}
               | Foreground{foreground::muted};
        });
        Spacer();
        icon(*muted ? assets::icons::mic_off : assets::icons::mic, 18)
           | Foreground{*muted ? ColorStyle(kRed) : foreground::muted}
           | Frame{28, 28}
           | Background{[=] {
                 if (*muted) {
                     Fill(RoundedRectangle{4}, rgb(0xf23f42, 0.25));
                 }
             }}
           | OnClick{[=] {
                 muted = !*muted;
             }}
           | Accessibility{
               .role = Role::Toggle,
               .label = "Mute",
               .selected = *muted,
           };
    }) | Padding{8}
       | Background{background::panel};
});

} // namespace

Component const sidebar([](ServerPtr server) {
    Column([=] {
        WindowDragBox({.window_buttons = std::nullopt}, [=] {
            Text(server->name)
               | Font{
                   .size = 15,
                   .weight = Weight::Bold,
               }
               | MaxLines{1}
               | Foreground{foreground::strong}
               | kLeft
               | Padding{16, 0};
        }) | Frame{.height = 48};
        Fill(Rectangle{}, background::rail)
           | Frame{.height = 1};
        Scroll([=] {
            Column({.spacing = 12}, [=] {
                for (Section const &section : server->sections) {
                    Keyed(
                       section.name,
                       section_list,
                       section,
                       server->open);
                }
            }) | Padding{8, 12};
        });
        user_panel();
    }) | Frame{.width = 232}
       | Background{background::sidebar};
});

} // namespace chat

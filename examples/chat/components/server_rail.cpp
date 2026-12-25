#include "components/server_rail.hpp"

#include "components/badge.hpp"
#include "theme.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"

#include <vector>

namespace chat {

namespace {

Component const server_button([](ServerPtr server,
                                 State<ServerPtr> open) {
    State hovered{false};
    bool const selected = *open == server;
    bool const active = selected || *hovered;
    int unread = 0;
    for (Section const &section : server->sections) {
        for (ChannelPtr const &channel : section.channels) {
            unread += *channel->unread;
        }
    }

    Text(server->initials)
       | Font{
           .size = 15,
           .weight = Weight::Semibold,
       }
       | Foreground{active ? ColorStyle(kWhite) : foreground::strong}
       | Frame{48, 48}
       | Background{[=] {
             Fill(
                active ? Shape{RoundedRectangle{15}} : Shape{Circle{}},
                active ? PaintStyle(server->color) : background::chat);
         }}
       | OnClick{[=] {
             open = server;
         }}
       | Hovered{hovered}
       | Overlay{{Align::End, Align::End}, [=] {
                     if (unread > 0) {
                         badge(unread);
                     }
                 }}
       | Padding{12, 0}
       | Overlay{{Align::Start, Align::Center}, [=] {
                     if (active || unread > 0) {
                         Fill(RoundedRectangle{2}, foreground::strong)
                            | Frame{4, selected ? 36.0 : *hovered ? 20.0
                                                                  : 8.0};
                     }
                 }};
});

} // namespace

Component const server_rail([](std::vector<ServerPtr> servers,
                               State<ServerPtr> open) {
    Column({.spacing = 8}, [=] {
        WindowDragBox({.window_buttons = Alignment{Align::Center, Align::Center}})
           | Frame{72, 48};
        for (ServerPtr const &server : servers) {
            Keyed(
               server->name,
               server_button,
               server,
               open);
        }
        Fill(Rectangle{}, background::line)
           | Frame{32, 2};
        Spacer();
    }) | Background{background::rail};
});

} // namespace chat

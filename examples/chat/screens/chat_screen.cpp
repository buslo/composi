#include "screens/chat_screen.hpp"

#include "components/member_list.hpp"
#include "components/message_list.hpp"
#include "components/server_rail.hpp"
#include "components/sidebar.hpp"
#include "model.hpp"
#include "theme.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/remember.hpp"
#include "composi/reactive/state.hpp"

#include <vector>

namespace chat {

Component const chat_screen([] {
    std::vector<ServerPtr> const &servers = remember(make_servers);
    State server{servers[0]};
    State members{true};
    State light{false};
    State writing{true}; // the message input has the focus, also after a change of the channel
    ChannelPtr const channel = *(*server)->open;

    ProvideTheme(*light ? kLight : kDark, [=] {
        Row([=] {
            server_rail(servers, server);
            sidebar(*server);
            Keyed(
               channel->name,
               message_list,
               channel,
               members,
               light,
               writing); // each channel starts at its end
            if (*members) {
                member_list();
            }
        }) | Foreground{foreground::primary};
    });
});

} // namespace chat

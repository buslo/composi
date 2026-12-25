#include "components/message_list.hpp"

#include "components/composer.hpp"
#include "components/message_row.hpp"
#include "server.hpp"
#include "theme.hpp"

#include "composi/query/mutation.hpp"
#include "composi/query/query.hpp"
#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"

#include <cstddef>
#include <optional>
#include <string>

namespace chat {

namespace {

Component const chat_header([](ChannelPtr channel,
                               State<bool> members,
                               State<bool> light) {
    Mutation<AddMany> const add_many;

    Column([=] {
        WindowDragBox({.window_buttons = std::nullopt}, [=] {
            Row({.spacing = 10}, [=] {
                Text("# " + channel->name)
                   | Font{
                       .size = 15,
                       .weight = Weight::Bold,
                   }
                   | MaxLines{1}
                   | Foreground{foreground::strong};
                Fill(Rectangle{}, background::line)
                   | Frame{1, 24};
                Text(channel->topic)
                   | Font{.size = 12}
                   | MaxLines{1}
                   | Foreground{foreground::muted}
                   | kLeft;
                Button("+10,000", [=] {
                    add_many(channel->id);
                }) | Disabled{add_many.is_loading()};
                Button(*light ? "Dark" : "Light", [=] {
                    light = !*light;
                });
                Button(*members ? "Hide members" : "Members", [=] {
                    members = !*members;
                });
            }) | Padding{16, 0};
        }) | Frame{.height = 48};
        Fill(Rectangle{}, background::rail)
           | Frame{.height = 1};
    }) | Background{background::bar};
});

} // namespace

Component const message_list([](ChannelPtr channel,
                                State<bool> members,
                                State<bool> light,
                                State<bool> writing) {
    Query<GetMessages> const query{channel->id};
    auto const messages = query.value(); // the rows share one copy

    Scroll({.start = Align::End}, [=] {
        Column(
           {
               .spacing = 6,
               .align = Align::Start,
           },
           [=] {
               Text("#")
                  | Font{
                      .size = 32,
                      .weight = Weight::Bold,
                  }
                  | Foreground{foreground::strong}
                  | Frame{60, 60}
                  | Background{[] {
                        Fill(Circle{}, background::selected);
                    }};
               Text("Welcome to #" + channel->name)
                  | Font{
                      .size = 24,
                      .weight = Weight::Bold,
                  }
                  | Foreground{foreground::strong};
               Text("This is the start of the channel.")
                  | Foreground{foreground::muted};
           })
           | kLeft
           | Padding{16};
        if (!messages) {
            Spinner()
               | Frame{.width = kInfinity};
        }
        LazyColumn(
           messages ? messages->size() : 0,
           [=](std::size_t i) {
               return static_cast<std::size_t>((*messages)[i].id);
           },
           [=](std::size_t i) {
               bool const first = i == 0 || (*messages)[i - 1].author != (*messages)[i].author;
               message_row(
                  channel,
                  (*messages)[i],
                  first);
           });
        Spacer()
           | Frame{.height = 16};
    }) | SafeAreaInset{Edge::Top, [=] {
                           chat_header(
                              channel,
                              members,
                              light);
                       }}
       | SafeAreaInset{Edge::Bottom, [=] {
                           composer(channel, writing);
                       }}
       | Background{background::chat};
});

} // namespace chat

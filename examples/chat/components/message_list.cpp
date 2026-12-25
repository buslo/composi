#include "components/message_list.hpp"

#include "components/composer.hpp"
#include "components/message_row.hpp"
#include "theme.hpp"

#include "compose/appkit/widgets.hpp"

#include "compose/composition/component.hpp"
#include "compose/reactive/state.hpp"

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace chat {

namespace {

std::vector<std::string> const kSamples{
    "Looks good to me.",
    "This message is long enough for a second line when the window is narrow or when the list of members is open.",
    "🚀",
};

Component const chat_header([](ChannelPtr channel, State<bool> members, State<bool> light) {
    Column([=] {
        WindowDragBox({.window_buttons = std::nullopt}, [=] {
            Row({.spacing = 10}, [=] {
                Text("# " + channel->name)
                   | Font{.size = 15, .weight = Weight::Bold}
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
                    std::vector<Message> all = channel->messages.peek();
                    for (int i = 0; i < 10'000; ++i) {
                        int const id = static_cast<int>(all.size());
                        all.push_back({.id = id, .author = static_cast<std::size_t>(id / 3) % people.size(), .time = "Today at 11:03", .text = "Message " + std::to_string(id) + ". " + kSamples[static_cast<std::size_t>(id) % kSamples.size()]});
                    }
                    channel->messages = std::move(all);
                });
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

Component const message_list([](ChannelPtr channel, State<bool> members, State<bool> light, State<bool> writing) {
    auto const messages = std::make_shared<std::vector<Message> const>(*channel->messages); // the rows share one copy

    Scroll({.start = Align::End}, [=] {
        Column({.spacing = 6, .align = Align::Start}, [=] {
            Text("#")
               | Font{.size = 32, .weight = Weight::Bold}
               | Foreground{foreground::strong}
               | Frame{60, 60}
               | Background{[] {
                     Fill(Circle{}, background::selected);
                 }};
            Text("Welcome to #" + channel->name)
               | Font{.size = 24, .weight = Weight::Bold}
               | Foreground{foreground::strong};
            Text("This is the start of the channel.")
               | Foreground{foreground::muted};
        }) | kLeft
           | Padding{16};
        LazyColumn(
            messages->size(),
            [=](std::size_t i) { return static_cast<std::size_t>((*messages)[i].id); },
            [=](std::size_t i) {
                bool const first = i == 0 || (*messages)[i - 1].author != (*messages)[i].author;
                message_row(channel, (*messages)[i], first);
            });
        Spacer()
           | Frame{.height = 16};
    }) | SafeAreaInset{Edge::Top, [=] {
                           chat_header(channel, members, light);
                       }}
       | SafeAreaInset{Edge::Bottom, [=] {
                           composer(channel, writing);
                       }}
       | Background{background::chat};
});

} // namespace chat

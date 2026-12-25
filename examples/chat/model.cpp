#include "model.hpp"

#include "assets.hpp"
#include "theme.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/reactive/state.hpp"

#include <cstddef>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace chat {

namespace {

ChannelPtr make_channel(int id,
                        std::string name,
                        std::string topic,
                        int unread = 0) {
    return std::make_shared<Channel>(
       id,
       std::move(name),
       std::move(topic),
       State<int>{unread},
       State<std::string>{""});
}

ServerPtr make_server(std::string name,
                      std::string initials,
                      Color color,
                      std::vector<Section> sections) {
    ChannelPtr const first = sections[0].channels[0];
    return std::make_shared<Server>(
       std::move(name),
       std::move(initials),
       color,
       std::move(sections),
       State<ChannelPtr>{first});
}

} // namespace

std::vector<Person> const people{
    {
        "You",
        "ME",
        kAccent,
        kGreen,
        "Online",
    },
    {
        "Ada",
        "AD",
        rgb(0xeb459e),
        kGreen,
        "Reads a very long paper about the layout of flexible boxes",
    },
    {
        "Linus",
        "LI",
        rgb(0xe67e22),
        kYellow,
        "Away",
    },
    {
        "Grace",
        "GR",
        rgb(0x1abc9c),
        kGreen,
        "Finds a bug",
    },
    {
        "Dennis",
        "DE",
        rgb(0x3498db),
        kRed,
        "Do not disturb",
    },
    {
        "Barbara",
        "BA",
        rgb(0x9b59b6),
        kOffline,
        "",
    },
    {
        "Ken",
        "KE",
        rgb(0x95a5a6),
        kOffline,
        "",
    },
};

std::vector<ServerPtr> make_servers() {
    return {
        make_server(
           "composi",
           "C++",
           kAccent,
           {
               {
                   "TEXT CHANNELS",
                   {
                       make_channel(
                          1,
                          "general",
                          "Talk about anything. The topic is long, so the header must cut it and keep its buttons on the right."),
                       make_channel(
                          2,
                          "layout",
                          "Offers and sizes",
                          3),
                       make_channel(
                          3,
                          "a-channel-with-a-name-that-is-too-long",
                          "",
                          120),
                   },
               },
               {
                   "VOICE CHANNELS",
                   {
                       make_channel(
                          4,
                          "standup",
                          "Every day at 10:00"),
                   },
               },
           }),
        make_server(
           "Terminal fans",
           "TF",
           kGreen,
           {
               {
                   "TEXT CHANNELS",
                   {
                       make_channel(
                          5,
                          "vt100",
                          "80 x 24",
                          7),
                   },
               },
           }),
        make_server(
           "Photos",
           "📷",
           rgb(0xe67e22),
           {
               {
                   "TEXT CHANNELS",
                   {
                       make_channel(
                          6,
                          "sunsets",
                          "Only sunsets"),
                   },
               },
           }),
    };
}

std::map<int, std::vector<Message>> sample_messages() {
    std::map<int, std::vector<Message>> all{
        {
            1,
            {
                {
                    .author = 1,
                    .time = "Today at 10:12",
                    .text = "Good morning! The layout package has rows, columns, and boxes now.",
                },
                {
                    .author = 1,
                    .time = "Today at 10:12",
                    .text = "A second message from the same person has no picture and no name.",
                },
                {
                    .author = 2,
                    .time = "Today at 10:20",
                    .text = "Does a long message wrap correctly next to a picture? This one has enough words for more than one line, even in a wide window, and it changes its height when you change the width of the window or hide the list of members.",
                    .reactions = {
                        {
                            "👍",
                            3,
                            true,
                        },
                        {"🎉", 12},
                        {"👀", 1},
                    },
                },
                {
                    .author = 3,
                    .time = "Today at 10:31",
                    .text = "An image, cut to a shape:",
                    .reactions = {
                        {"🌅", 4},
                    },
                    .image = assets::sunset,
                },
                {
                    .author = 4,
                    .time = "Today at 10:45",
                    .text = "Line one\nLine two\nLine three 日本語 العربية é",
                },
                {
                    .author = 0,
                    .time = "Today at 11:01",
                    .text = "Write a message and press Enter, or press +10,000 to add many.",
                },
            },
        },
        {
            2,
            {
                {
                    .author = 3,
                    .time = "Yesterday at 17:40",
                    .text = "The parent offers, and the child picks.",
                },
            },
        },
        {
            5,
            {
                {
                    .author = 6,
                    .time = "1978",
                    .text = "It has a real bell.",
                },
            },
        },
        {
            6,
            {
                {
                    .author = 1,
                    .time = "Today at 06:10",
                    .text = "",
                    .image = assets::sunset,
                },
            },
        },
    };
    for (auto &[channel, messages] : all) {
        for (std::size_t i = 0; i < messages.size(); ++i) {
            messages[i].id = static_cast<int>(i);
        }
    }
    return all;
}

} // namespace chat

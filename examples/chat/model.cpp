#include "model.hpp"

#include "assets.hpp"
#include "theme.hpp"

#include "compose/appkit/widgets.hpp"

#include "compose/reactive/state.hpp"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace chat {

namespace {

ChannelPtr make_channel(std::string name, std::string topic, int unread = 0, std::vector<Message> messages = {}) {
    for (std::size_t i = 0; i < messages.size(); ++i) {
        messages[i].id = static_cast<int>(i);
    }
    return std::make_shared<Channel>(std::move(name), std::move(topic), State<std::vector<Message>>{std::move(messages)}, State<int>{unread}, State<std::string>{""});
}

ServerPtr make_server(std::string name, std::string initials, Color color, std::vector<Section> sections) {
    ChannelPtr const first = sections[0].channels[0];
    return std::make_shared<Server>(std::move(name), std::move(initials), color, std::move(sections), State<ChannelPtr>{first});
}

} // namespace

std::vector<Person> const people{
    {"You", "ME", kAccent, kGreen, "Online"},
    {"Ada", "AD", rgb(0xeb459e), kGreen, "Reads a very long paper about the layout of flexible boxes"},
    {"Linus", "LI", rgb(0xe67e22), kYellow, "Away"},
    {"Grace", "GR", rgb(0x1abc9c), kGreen, "Finds a bug"},
    {"Dennis", "DE", rgb(0x3498db), kRed, "Do not disturb"},
    {"Barbara", "BA", rgb(0x9b59b6), kOffline, ""},
    {"Ken", "KE", rgb(0x95a5a6), kOffline, ""},
};

void Channel::add(std::size_t author, std::string text) {
    std::vector<Message> all = messages.peek();
    all.push_back({.id = static_cast<int>(all.size()), .author = author, .time = "Today at 11:02", .text = std::move(text)});
    messages = std::move(all);
}

void Channel::react(int id, std::string const &emoji) {
    std::vector<Message> all = messages.peek();
    std::vector<Reaction> &reactions = all[static_cast<std::size_t>(id)].reactions;
    auto const found = std::ranges::find(reactions, emoji, &Reaction::emoji);
    if (found != reactions.end()) {
        toggle(id, static_cast<std::size_t>(found - reactions.begin()));
        return;
    }
    reactions.push_back({emoji, 1, true});
    messages = std::move(all);
}

void Channel::toggle(int id, std::size_t reaction) {
    std::vector<Message> all = messages.peek();
    Reaction &changed = all[static_cast<std::size_t>(id)].reactions[reaction];
    changed.mine = !changed.mine;
    changed.count += changed.mine ? 1 : -1;
    messages = std::move(all);
}

std::vector<ServerPtr> make_servers() {
    return {
        make_server(
           "compose-cpp",
           "C++",
           kAccent,
           {
               {"TEXT CHANNELS", {
                                     make_channel("general", "Talk about anything. The topic is long, so the header must cut it and keep its buttons on the right.", 0, {
                                                                                                                                                                            {.author = 1, .time = "Today at 10:12", .text = "Good morning! The layout package has rows, columns, and boxes now."},
                                                                                                                                                                            {.author = 1, .time = "Today at 10:12", .text = "A second message from the same person has no picture and no name."},
                                                                                                                                                                            {.author = 2, .time = "Today at 10:20", .text = "Does a long message wrap correctly next to a picture? This one has enough words for more than one line, even in a wide window, and it changes its height when you change the width of the window or hide the list of members.", .reactions = {{"👍", 3, true}, {"🎉", 12}, {"👀", 1}}},
                                                                                                                                                                            {.author = 3, .time = "Today at 10:31", .text = "An image, cut to a shape:", .reactions = {{"🌅", 4}}, .image = assets::sunset},
                                                                                                                                                                            {.author = 4, .time = "Today at 10:45", .text = "Line one\nLine two\nLine three 日本語 العربية é"},
                                                                                                                                                                            {.author = 0, .time = "Today at 11:01", .text = "Write a message and press Enter, or press +10,000 to add many."},
                                                                                                                                                                        }),
                                     make_channel("layout", "Offers and sizes", 3, {{.author = 3, .time = "Yesterday at 17:40", .text = "The parent offers, and the child picks."}}),
                                     make_channel("a-channel-with-a-name-that-is-too-long", "", 120),
                                 }},
               {"VOICE CHANNELS", {make_channel("standup", "Every day at 10:00")}},
           }),
        make_server("Terminal fans", "TF", kGreen, {{"TEXT CHANNELS", {make_channel("vt100", "80 x 24", 7, {{.author = 6, .time = "1978", .text = "It has a real bell."}})}}}),
        make_server("Photos", "📷", rgb(0xe67e22), {{"TEXT CHANNELS", {make_channel("sunsets", "Only sunsets", 0, {{.author = 1, .time = "Today at 06:10", .text = "", .image = assets::sunset}})}}}),
    };
}

} // namespace chat

#pragma once

#include "compose/appkit/widgets.hpp"

#include "compose/reactive/state.hpp"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace chat {

using namespace compose;
using namespace compose::appkit;

struct Person {
    std::string name;
    std::string initials;
    Color color;
    Color status;
    std::string activity;
};

struct Reaction {
    std::string emoji;
    int count = 0;
    bool mine = false;
    bool operator==(Reaction const &) const = default;
};

struct Message {
    int id = 0;
    std::size_t author = 0;
    std::string time;
    std::string text;
    std::vector<Reaction> reactions = {};
    std::string image = {};
    bool operator==(Message const &) const = default; // State compares its values
};

struct Channel {
    std::string name;
    std::string topic;
    State<std::vector<Message>> messages;
    State<int> unread;
    State<std::string> draft; // each channel keeps the text that the user did not send yet

    void add(std::size_t author, std::string text);

    /// Adds or removes the reaction of the user.
    void react(int id, std::string const &emoji);
    void toggle(int id, std::size_t reaction);
};

using ChannelPtr = std::shared_ptr<Channel>;

struct Section {
    std::string name;
    std::vector<ChannelPtr> channels;
};

struct Server {
    std::string name;
    std::string initials;
    Color color;
    std::vector<Section> sections;
    State<ChannelPtr> open; // the channel that the user sees
};

using ServerPtr = std::shared_ptr<Server>;

extern std::vector<Person> const people; // the first one is the user

std::vector<ServerPtr> make_servers();

} // namespace chat

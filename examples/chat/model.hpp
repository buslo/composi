#pragma once

#include "composi/ui/widgets.hpp"

#include "composi/reactive/state.hpp"

#include <cstddef>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace chat {

using namespace composi;
using namespace composi::ui;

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
    bool operator==(Message const &) const = default;
};

struct Channel {
    int id = 0;
    std::string name;
    std::string topic;
    State<int> unread;
    State<std::string> draft; // each channel keeps the text that the user did not send yet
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

/// The messages of each channel, by the id of the channel.
std::map<int, std::vector<Message>> sample_messages();

} // namespace chat

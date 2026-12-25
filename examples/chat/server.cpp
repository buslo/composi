#include "server.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

namespace chat {

namespace {

std::array<std::string, 3> const kSamples{
    "Looks good to me.",
    "This message is long enough for a second line when the window is narrow or when the list of members is open.",
    "🚀",
};

// The server and the optimistic update make the same change.
void apply(std::vector<Message> &all,
           SendMessage::Input const &input) {
    all.push_back({
        .id = static_cast<int>(all.size()),
        .author = 0,
        .time = "Today at 11:02",
        .text = input.text,
    });
}

void apply(std::vector<Message> &all,
           React::Input const &input) {
    std::vector<Reaction> &reactions = all[static_cast<std::size_t>(input.message)].reactions;
    auto found = std::ranges::find(
       reactions,
       input.emoji,
       &Reaction::emoji);
    if (found == reactions.end()) {
        if (!input.on) {
            return;
        }
        found = reactions.insert(
           found,
           {
               input.emoji,
               0,
               false,
           });
    }
    if (found->mine != input.on) {
        found->mine = input.on;
        found->count += input.on ? 1 : -1;
    }
}

} // namespace

void Backend::wait() {
    std::this_thread::sleep_for(std::chrono::milliseconds(80));
}

std::vector<Message> GetMessages::run(Backend &backend,
                                      int const &channel,
                                      std::stop_token) {
    return backend.request(channel, [](std::vector<Message> const &all) {
        return all;
    });
}

void SendMessage::run(Backend &backend,
                      Input const &input,
                      std::stop_token) {
    backend.request(input.channel, [&](std::vector<Message> &all) {
        apply(all, input);
    });
}

void SendMessage::optimistic(QueryPatch &patch,
                             Input const &input) {
    patch.update<GetMessages>(input.channel, [=](std::vector<Message> &all) {
        apply(all, input);
    });
}

void React::run(Backend &backend,
                Input const &input,
                std::stop_token) {
    backend.request(input.channel, [&](std::vector<Message> &all) {
        apply(all, input);
    });
}

void React::optimistic(QueryPatch &patch,
                       Input const &input) {
    patch.update<GetMessages>(input.channel, [=](std::vector<Message> &all) {
        apply(all, input);
    });
}

void AddMany::run(Backend &backend,
                  int const &channel,
                  std::stop_token) {
    backend.request(channel, [](std::vector<Message> &all) {
        for (int i = 0; i < 10'000; ++i) {
            int const id = static_cast<int>(all.size());
            all.push_back({
                .id = id,
                .author = static_cast<std::size_t>(id / 3) % people.size(),
                .time = "Today at 11:03",
                .text = "Message " + std::to_string(id) + ". " + kSamples[static_cast<std::size_t>(id) % kSamples.size()],
            });
        }
    });
}

} // namespace chat

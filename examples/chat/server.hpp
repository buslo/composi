#pragma once

#include "model.hpp"

#include "composi/query/key.hpp"
#include "composi/query/query_patch.hpp"

#include <map>
#include <mutex>
#include <stop_token>
#include <string>
#include <vector>

namespace chat {

/// A server in memory, with the messages of each channel. More than one thread uses it at the same time.
class Backend {
public:
    /// Waits for a short time, as with a real server, and then gives the messages of the channel to `work`.
    template <class Work>
    auto request(int channel,
                 Work const &work) {
        wait();
        std::lock_guard const lock(mutex_);
        return work(messages_[channel]);
    }

private:
    static void wait();

    std::mutex mutex_;
    std::map<int, std::vector<Message>> messages_ = sample_messages();
};

/// The messages of a channel. The oldest one is first.
struct GetMessages {
    static QueryKey key(int const &channel) {
        return QueryKey{"messages", channel};
    }
    static std::vector<Message> run(Backend &backend,
                                    int const &channel,
                                    std::stop_token stop);
};

/// Adds a message of the user.
struct SendMessage {
    struct Input {
        int channel = 0;
        std::string text;
        bool operator==(Input const &) const = default;
    };
    static std::vector<QueryKey> invalidates(Input const &input) {
        return {GetMessages::key(input.channel)};
    }
    static void optimistic(QueryPatch &patch,
                           Input const &input);
    static void run(Backend &backend,
                    Input const &input,
                    std::stop_token stop);
};

/// Adds or removes the reaction of the user. It says which one, so two fast clicks have the right end.
struct React {
    struct Input {
        int channel = 0;
        int message = 0;
        std::string emoji;
        bool on = false;
        bool operator==(Input const &) const = default;
    };
    static std::vector<QueryKey> invalidates(Input const &input) {
        return {GetMessages::key(input.channel)};
    }
    static void optimistic(QueryPatch &patch,
                           Input const &input);
    static void run(Backend &backend,
                    Input const &input,
                    std::stop_token stop);
};

/// Adds 10,000 messages to a channel, for a long list.
struct AddMany {
    static std::vector<QueryKey> invalidates(int const &channel) {
        return {GetMessages::key(channel)};
    }
    static void run(Backend &backend,
                    int const &channel,
                    std::stop_token stop);
};

} // namespace chat

#pragma once

#include "mail_text.hpp"
#include "model.hpp"

#include "composi/query/key.hpp"
#include "composi/query/query_patch.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <functional>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <vector>

namespace mail {

/// A server in memory. Each request waits for a short time, as with a real one, and fails while `offline` is true.
/// More than one thread uses it at the same time.
class Server {
public:
    std::atomic<bool> offline = false;

    /// Waits, and then gives the messages to `work`. The newest one is first.
    template <class Work>
    auto request(std::stop_token const &stop,
                 Work const &work) {
        wait(stop);
        std::lock_guard const lock(mutex_);
        return work(mails_);
    }

private:
    void wait(std::stop_token const &stop) const;

    std::mutex mutex_;
    std::vector<Mail> mails_ = sample_mails();
};

// The requests. All keys start with "mails". The ones with `save` show their last value after the next start.

/// The messages of a folder, 25 at a time.
struct ListMails {
    struct Input {
        Folder folder = Folder::Inbox;
        std::string search = {};
        std::optional<int> after = {}; // the last message of the page before
        bool operator==(Input const &) const = default;
    };
    static constexpr std::size_t page_size = 25;
    static QueryKey key(Input const &input) {
        return QueryKey{
            "mails",
            "list",
            input.folder,
        };
    }
    static std::vector<Mail> run(Server &server,
                                 Input const &input,
                                 std::stop_token stop);
    static std::optional<Input> next(Input const &input,
                                     std::vector<Mail> const &page);
    static std::string save(std::vector<Mail> const &page) {
        return text_of(page);
    }
    static std::vector<Mail> restore(std::string const &text) {
        return mails_of(text);
    }
    /// Not for a search, because each letter would make a file.
    static std::string file_name(Input const &input) {
        return input.search.empty() ? std::to_string(static_cast<int>(input.folder)) : "";
    }
};

struct GetMail {
    static QueryKey key(int const &id) {
        return QueryKey{
            "mails",
            "one",
            id,
        };
    }
    static Mail run(Server &server,
                    int const &id,
                    std::stop_token stop);
    static std::string save(Mail const &mail) {
        return text_of({mail});
    }
    static Mail restore(std::string const &text) {
        return mails_of(text).at(0);
    }
};

/// The number next to each folder, in the order of kFolders.
struct CountMails {
    static QueryKey key() {
        return QueryKey{"mails", "counts"};
    }
    static std::array<int, kFolders.size()> run(Server &server,
                                                std::stop_token stop);
    static std::string save(std::array<int, kFolders.size()> const &counts);
    static std::array<int, kFolders.size()> restore(std::string const &text);
};

/// Changes the parts that have a value.
struct ChangeMail {
    struct Input {
        int id = 0;
        std::optional<Folder> folder = {};
        std::optional<bool> unread = {};
        std::optional<bool> starred = {};
        bool operator==(Input const &) const = default;
    };
    static std::vector<QueryKey> invalidates(Input const &input) {
        return {
            QueryKey{"mails", "list"},
            QueryKey{"mails", "counts"},
            GetMail::key(input.id),
        };
    }
    static void optimistic(QueryPatch &patch,
                           Input const &input);
    static void run(Server &server,
                    Input const &input,
                    std::stop_token stop);
};

/// Adds a message to its folder.
struct SaveMail {
    struct Input {
        Mail mail;
        std::optional<int> replaces = {}; // the draft that goes away
        bool operator==(Input const &) const = default;
    };
    static std::vector<QueryKey> invalidates() {
        return {QueryKey{"mails", "list"}, QueryKey{"mails", "counts"}};
    }
    static void run(Server &server,
                    Input const &input,
                    std::stop_token stop);
};

/// Stands for a message that another person sends. A real server would tell the app about it.
struct ReceiveMail {
    static std::vector<QueryKey> invalidates() {
        return SaveMail::invalidates();
    }
    static Mail run(Server &server,
                    std::stop_token stop);
};

struct DeleteMail {
    static std::vector<QueryKey> invalidates() {
        return SaveMail::invalidates();
    }
    static void optimistic(QueryPatch &patch,
                           int const &id);
    static void run(Server &server,
                    int const &id,
                    std::stop_token stop);
};

} // namespace mail

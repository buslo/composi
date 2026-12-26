#pragma once

#include "assets.hpp"

#include "composi/ui/widgets.hpp"

#include <array>
#include <string>
#include <variant>
#include <vector>

namespace mail {

using namespace composi;

enum class Folder {
    Inbox,
    Starred, // each message with a star, from all folders except Trash
    Drafts,
    Sent,
    Archive,
    Trash
};

struct FolderInfo {
    Folder folder;
    char const *name;
    char const *icon;
};

inline constexpr std::array<FolderInfo, 6> kFolders{{
    {
        Folder::Inbox,
        "Inbox",
        assets::icons::inbox,
    },
    {
        Folder::Starred,
        "Starred",
        assets::icons::star,
    },
    {
        Folder::Drafts,
        "Drafts",
        assets::icons::file_pen,
    },
    {
        Folder::Sent,
        "Sent",
        assets::icons::send,
    },
    {
        Folder::Archive,
        "Archive",
        assets::icons::archive,
    },
    {
        Folder::Trash,
        "Trash",
        assets::icons::trash_2,
    },
}};

struct Mail {
    int id = 0;
    std::string from;
    std::string to;
    std::string subject;
    std::string time;
    std::string body;
    Folder folder = Folder::Inbox;
    bool unread = false;
    bool starred = false;
    std::string attachment = {};
    bool operator==(Mail const &) const = default;
};

/// The address of a message, for a notification and for other apps.
inline std::string link_to(int id) {
    return "heron://mail/" + std::to_string(id);
}

/// What the pointer carries while the user drags a message.
struct MailId {
    int value = 0;
    Folder folder = Folder::Inbox; // the one that it comes from
};

// The routes. Each one is a screen: the sidebar, the messages of a folder, and one message.
struct FolderList {
    bool operator==(FolderList const &) const = default;
};
struct MailList {
    Folder folder = Folder::Inbox;
    bool operator==(MailList const &) const = default;
};
struct OpenMail {
    int id = 0;
    bool operator==(OpenMail const &) const = default;
};
using Route = std::variant<FolderList, MailList, OpenMail>;

extern std::string const kMe; // the address of the user

/// The newest one is first, and has the highest id.
std::vector<Mail> sample_mails();

} // namespace mail

#pragma once

#include "assets.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/reactive/state.hpp"

#include <array>
#include <functional>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace mail {

using namespace composi;

enum class Folder { Inbox,
                    Starred, // each message with a star, from all folders except Trash
                    Drafts,
                    Sent,
                    Archive,
                    Trash };

struct FolderInfo {
    Folder folder;
    char const *name;
    char const *icon;
};

inline constexpr std::array<FolderInfo, 6> kFolders{{
    {Folder::Inbox, "Inbox", assets::icons::inbox},
    {Folder::Starred, "Starred", assets::icons::star},
    {Folder::Drafts, "Drafts", assets::icons::file_pen},
    {Folder::Sent, "Sent", assets::icons::send},
    {Folder::Archive, "Archive", assets::icons::archive},
    {Folder::Trash, "Trash", assets::icons::trash_2},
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
    bool operator==(Mail const &) const = default; // State compares its values
};

/// What the pointer carries while the user drags a message.
struct MailId {
    int value = 0;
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

std::vector<Mail> sample_mails();

/// The state of the app. A copy shares the same State.
struct Mailbox {
    State<std::vector<Mail>> mails{sample_mails()};
    State<int> next_id{100};
    ui::NavigationPath<Route> path{FolderList{}};
    State<std::string> search{""};
    ui::UndoHistory history; // of the moves between the folders
    State<bool> only_unread{false};
    State<std::optional<ui::Appearance>> theme{std::nullopt}; // nothing follows the system
    State<bool> sidebar_hidden{false};
    State<double> sidebar_width{210.0};
    State<double> list_width{330.0};

    /// The mode that the window shows. Only for a component in a Window.
    bool is_dark() const { return (*theme).value_or(ui::system_appearance.current()) == ui::Appearance::Dark; }

    State<bool> writing{false};
    State<std::optional<int>> draft{std::nullopt}; // the draft that the editor replaces
    State<std::string> to{""};
    State<std::string> subject{""};
    State<std::string> body{""};
    State<std::string> attachment{""}; // the name of the file

    /// The folder next to the sidebar, and the message next to it, or nothing.
    std::optional<Folder> folder() const;
    std::optional<int> open() const;

    std::vector<Mail> in(Folder folder) const; // without the messages that the search and the filter hide
    std::optional<Mail> find(int id) const;
    std::optional<Mail> current() const;
    void change(int id, std::function<void(Mail &)> const &edit) const;
    void show(int id) const;
    void close(int id) const;
    /// Opens the message after the open one, or before it with a `step` of -1.
    void move(int step) const;
    void put(int id, Folder target) const;
    void toggle_star(int id) const;
    void toggle_unread(int id) const;
    void write(std::string receiver = "", std::string title = "", std::string text = "", std::string file = "", std::optional<int> replaces = {}) const;
    void reply(Mail const &mail) const;
    /// Closes the editor. Without a folder, its text is gone.
    void finish(std::optional<Folder> target) const;
};

} // namespace mail

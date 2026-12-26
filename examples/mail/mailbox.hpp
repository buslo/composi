#pragma once

#include "model.hpp"
#include "server.hpp"

#include "composi/query/mutation.hpp"
#include "composi/ui/widgets.hpp"

#include "composi/reactive/state.hpp"

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace mail {

/// The state of the app. The messages are not here, because the queries read them from the server. A copy shares the same State.
struct Mailbox {
    std::shared_ptr<Server> server;
    Mutation<ChangeMail> change;
    Mutation<ReceiveMail> receive;

    ui::SettingsStore settings{"example.heron"}; // the look of the window, for the next start

    ui::NavigationPath<Route> path{FolderList{}};
    State<std::string> search{""};
    ui::UndoHistory history{}; // of the moves between the folders
    State<bool> only_unread{false};
    State<std::optional<ui::Appearance>> theme = settings.state(
       "theme",
       std::optional<ui::Appearance>{}); // nothing follows the system
    State<bool> sidebar_hidden = settings.state("sidebar_hidden", false);
    State<double> sidebar_width = settings.state("sidebar_width", 210.0);
    State<std::string> window_place = settings.state("window", "");
    State<double> list_width = settings.state("list_width", 330.0);
    State<bool> offline = settings.state("offline", false); // also after the next start, to show the values of the files

    State<bool> window_open{true};
    State<bool> tray_open{false}; // the small window at the icon in the menu bar

    ui::Toasts toasts{};

    /// The mode that the window shows. Only for a component in a Window.
    bool is_dark() const {
        return (*theme).value_or(ui::system_appearance.current()) == ui::Appearance::Dark;
    }

    State<bool> writing{false};
    State<std::optional<int>> draft{std::nullopt}; // the draft that the editor replaces
    State<std::string> to{""};
    State<std::string> subject{""};
    State<std::string> body{""};
    State<std::string> attachment{""}; // the name of the file

    /// The folder next to the sidebar, and the message next to it, or nothing.
    std::optional<Folder> folder() const;
    std::optional<int> open() const;

    /// The first page of a folder, with the text of the search.
    ListMails::Input input_for(Folder folder) const {
        return {
            .folder = folder,
            .search = *search,
        };
    }
    /// The messages that pass the filter.
    std::vector<Mail> visible(std::vector<Mail> const &all) const;

    /// Shows the window of the app, and closes the one at the icon.
    void open_window() const;

    /// Gets a new message, and tells the user about it with a notification.
    void receive_mail() const;

    void show(Mail const &mail) const;

    /// Shows the message of heron://mail/7, for example from a notification.
    void open_link(ui::Url const &url) const;
    void show_in(Folder folder,
                 Mail const &mail) const;
    void close(int id) const;
    /// Opens the message after the open one in `list`, or before it with a `step` of -1.
    void move(std::vector<Mail> const &list,
              int step) const;
    void put(MailId const &mail,
             Folder target) const;
    void toggle_star(Mail const &mail) const;
    void toggle_unread(Mail const &mail) const;
    void set_offline(bool on) const;
    void write(std::string receiver = "",
               std::string title = "",
               std::string text = "",
               std::string file = "",
               std::optional<int> replaces = {}) const;
    void reply(Mail const &mail) const;
};

} // namespace mail

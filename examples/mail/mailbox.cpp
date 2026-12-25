#include "mailbox.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace mail {

std::optional<Folder> Mailbox::folder() const {
    auto const routes = path.routes();
    auto const *list = routes.size() > 1 ? std::get_if<MailList>(&routes[1]) : nullptr;
    return list != nullptr ? std::optional(list->folder) : std::nullopt;
}

std::optional<int> Mailbox::open() const {
    auto const routes = path.routes();
    auto const *mail = routes.size() > 2 ? std::get_if<OpenMail>(&routes[2]) : nullptr;
    return mail != nullptr ? std::optional(mail->id) : std::nullopt;
}

std::vector<Mail> Mailbox::visible(std::vector<Mail> const &all) const {
    std::optional<int> const open_id = open();
    std::vector<Mail> result;
    for (Mail const &mail : all) {
        if (!*only_unread || mail.unread || open_id == mail.id) { // the open message stays after it becomes read
            result.push_back(mail);
        }
    }
    return result;
}

void Mailbox::show(Mail const &mail) const {
    path.select_on(MailList{folder().value_or(Folder::Inbox)}, OpenMail{mail.id});
    if (mail.unread) {
        change({
            .id = mail.id,
            .unread = false,
        }); // without an alert, because the user did not ask for it
    }
}

void Mailbox::close(int id) const {
    if (open() == id) {
        path.pop();
    }
}

void Mailbox::move(std::vector<Mail> const &list,
                   int step) const {
    if (list.empty()) {
        return;
    }
    auto const found = std::ranges::find(
       list,
       open(),
       [](Mail const &mail) {
           return std::optional(mail.id);
       });
    if (found == list.end()) {
        show(list.front());
        return;
    }
    auto const next = std::clamp<std::ptrdiff_t>(
       found - list.begin() + step,
       0,
       std::ssize(list) - 1);
    show(list[static_cast<std::size_t>(next)]);
}

namespace {

/// Shows the error of a change that the user asked for.
auto alert(Mailbox const &box) {
    return [failed = box.failed, problem = box.problem](Failure const &failure) {
        problem = failure.message();
        failed = true;
    };
}

} // namespace

void Mailbox::put(MailId const &mail,
                  Folder target) const {
    if (mail.folder == target) {
        return;
    }
    // An undo changes only the folder, so the message keeps its star. The steps must not hold the history, so they do not capture the box.
    auto const move_to = [change = change, path = path, on_error = alert(*this), id = mail.value](Folder folder) {
        change(
           {
               .id = id,
               .folder = folder,
           },
           {.on_error = on_error});
        if (path.current() == Route{OpenMail{id}}) {
            path.pop();
        }
    };
    auto const info = std::ranges::find(
       kFolders,
       target,
       &FolderInfo::folder);
    history.run(
       std::string("Move to ") + info->name,
       [=] {
           move_to(target);
       },
       [=, from = mail.folder] {
           move_to(from);
       });
}

void Mailbox::toggle_star(Mail const &mail) const {
    change(
       {
           .id = mail.id,
           .starred = !mail.starred,
       },
       {.on_error = alert(*this)});
}

void Mailbox::toggle_unread(Mail const &mail) const {
    change(
       {
           .id = mail.id,
           .unread = !mail.unread,
       },
       {.on_error = alert(*this)});
}

void Mailbox::set_offline(bool on) const {
    offline = on;
    server->offline = on;
}

void Mailbox::write(std::string receiver,
                    std::string title,
                    std::string text,
                    std::string file,
                    std::optional<int> replaces) const {
    if (*writing) {
        return; // the editor has a text already
    }
    to = std::move(receiver);
    subject = std::move(title);
    body = std::move(text);
    attachment = std::move(file);
    draft = replaces;
    writing = true;
}

void Mailbox::reply(Mail const &mail) const {
    std::string const title = mail.subject.starts_with("Re: ") ? mail.subject : "Re: " + mail.subject;
    write(
       mail.from == "Me" ? mail.to : mail.from,
       title,
       "\n\n" + mail.from + " wrote:\n" + mail.body);
}

} // namespace mail

#include "model.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <functional>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace mail {

namespace {

bool contains(std::string const &text, std::string const &wanted) {
    auto const lower = [](char c) { return std::tolower(static_cast<unsigned char>(c)); };
    return !std::ranges::search(text, wanted, {}, lower, lower).empty() || wanted.empty();
}

} // namespace

std::string const kMe = "me@heron.example";

std::vector<Mail> sample_mails() {
    std::vector<Mail> mails{
        {.from = "Mira Okafor", .to = kMe, .subject = "Plan for the garden day", .time = "09:42", .body = "Good morning!\n\nThe garden day is on Saturday. We start at ten, and we need about three hours. I made a list of the plants and put it in the attachment.\n\nCan you bring the small shovel and two pairs of gloves? Tomas has the rest of the tools.\n\nIf it rains, we move to Sunday.\n\nMira", .unread = true, .starred = true, .attachment = "plants.pdf"},
        {.from = "Tomas Lind", .to = kMe, .subject = "The build is green again", .time = "09:15", .body = "Hello,\n\nThe test failed because two tests used the same file. Each test has its own folder now, and the last fifty runs passed.\n\nPlease look at the change when you have time.\n\nTomas", .unread = true},
        {.from = "Corner Library", .to = kMe, .subject = "Your book is ready", .time = "08:30", .body = "The book that you reserved is at the front desk. We keep it for seven days.\n\nWe are open from 9:00 to 18:00.", .unread = true},
        {.from = "Yuki Arai", .to = kMe, .subject = "Photos from the lake 日本語 é", .time = "Yesterday", .body = "I sorted the photos from the lake. The best one shows the heron at sunrise.\n\nTell me which ones you want in full size.", .starred = true, .attachment = "lake.zip"},
        {.from = "Priya Nair", .to = kMe, .subject = "Notes from the design meeting, with a subject that is too long for one line in the list", .time = "Yesterday", .body = "Hi,\n\nThese are the decisions from today:\n\n1. The list keeps its width when the window grows.\n2. The reader has a maximum width, because a long line is hard to read.\n3. The search looks at the sender, the subject, and the text.\n\nThe next meeting is on Thursday.\n\nPriya"},
        {.from = "Night Train Office", .to = kMe, .subject = "Your seat reservation", .time = "Monday", .body = "Coach 7, seat 42, next to the window.\n\nThe train leaves at 21:10 from platform 3. Please be there ten minutes before."},
        {.from = "Me", .to = "Mira Okafor", .subject = "Seeds", .time = "Sunday", .body = "I found the tomato seeds from last year. Do you want them?", .folder = Folder::Sent},
        {.from = "Me", .to = "Priya Nair", .subject = "Agenda for Thursday", .time = "Sunday", .body = "My points for Thursday:\n\n- ", .folder = Folder::Drafts},
        {.from = "Bike Workshop", .to = kMe, .subject = "The repair is done", .time = "Friday", .body = "The new brakes are on your bike. You can collect it tomorrow.", .folder = Folder::Archive},
    };
    for (std::size_t i = 0; i < mails.size(); ++i) {
        mails[i].id = static_cast<int>(i);
    }
    return mails;
}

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

std::vector<Mail> Mailbox::in(Folder folder) const {
    std::optional<int> const open_id = open();
    std::vector<Mail> result;
    for (Mail const &mail : *mails) {
        bool const here = folder == Folder::Starred ? mail.starred && mail.folder != Folder::Trash : mail.folder == folder;
        bool const passes = !*only_unread || mail.unread || open_id == mail.id; // the open message stays after it becomes read
        bool const found = contains(mail.from == "Me" ? mail.to : mail.from, *search) || contains(mail.subject, *search) || contains(mail.body, *search);
        if (here && passes && found) {
            result.push_back(mail);
        }
    }
    return result;
}

std::optional<Mail> Mailbox::find(int id) const {
    for (Mail const &mail : *mails) {
        if (mail.id == id) {
            return mail;
        }
    }
    return std::nullopt;
}

std::optional<Mail> Mailbox::current() const {
    std::optional<int> const id = open();
    return id ? find(*id) : std::nullopt;
}

void Mailbox::change(int id, std::function<void(Mail &)> const &edit) const {
    std::vector<Mail> all = *mails;
    for (Mail &mail : all) {
        if (mail.id == id) {
            edit(mail);
        }
    }
    mails = std::move(all);
}

void Mailbox::show(int id) const {
    path.select_on(MailList{folder().value_or(Folder::Inbox)}, OpenMail{id});
    change(id, [](Mail &mail) { mail.unread = false; });
}

void Mailbox::close(int id) const {
    if (open() == id) {
        path.pop();
    }
}

void Mailbox::move(int step) const {
    std::vector<Mail> const list = in(folder().value_or(Folder::Inbox));
    if (list.empty()) {
        return;
    }
    auto const found = std::ranges::find(list, open(), [](Mail const &mail) { return std::optional(mail.id); });
    if (found == list.end()) {
        show(list.front().id);
        return;
    }
    auto const next = std::clamp<std::ptrdiff_t>(found - list.begin() + step, 0, std::ssize(list) - 1);
    show(list[static_cast<std::size_t>(next)].id);
}

void Mailbox::put(int id, Folder target) const {
    std::optional<Mail> const mail = find(id);
    if (!mail || mail->folder == target) {
        return;
    }
    // An undo changes only the folder, so the other messages keep their stars and what the user read.
    auto const move_to = [mails = mails, id](Folder folder) {
        std::vector<Mail> all = *mails;
        for (Mail &one : all) {
            if (one.id == id) {
                one.folder = folder;
            }
        }
        mails = std::move(all);
    };
    auto const info = std::ranges::find(kFolders, target, &FolderInfo::folder);
    history.run(std::string("Move to ") + info->name, [=] { move_to(target); }, [=, from = mail->folder] { move_to(from); });
    close(id);
}

void Mailbox::toggle_star(int id) const {
    change(id, [](Mail &mail) { mail.starred = !mail.starred; });
}

void Mailbox::toggle_unread(int id) const {
    change(id, [](Mail &mail) { mail.unread = !mail.unread; });
}

void Mailbox::write(std::string receiver, std::string title, std::string text, std::string file, std::optional<int> replaces) const {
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
    write(mail.from == "Me" ? mail.to : mail.from, title, "\n\n" + mail.from + " wrote:\n" + mail.body);
}

void Mailbox::finish(std::optional<Folder> target) const {
    std::vector<Mail> all = *mails;
    if (*draft) {
        close(**draft);
        std::erase_if(all, [this](Mail const &mail) { return *draft == mail.id; });
    }
    bool const empty = (*to).empty() && (*subject).empty() && (*body).empty() && (*attachment).empty();
    if (target && !empty) {
        int const id = *next_id;
        next_id = id + 1;
        all.insert(all.begin(), Mail{.id = id, .from = "Me", .to = *to, .subject = *subject, .time = "Now", .body = *body, .folder = *target, .attachment = *attachment});
    }
    mails = std::move(all);
    writing = false;
}

} // namespace mail

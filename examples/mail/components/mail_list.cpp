#include "components/mail_list.hpp"

#include "assets.hpp"
#include "components/avatar.hpp"
#include "components/icon.hpp"
#include "components/icon_button.hpp"
#include "theme.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace mail {

namespace {

Component const mail_row([](Mail mail) {
    bool const mine = mail.from == "Me";

    Row({.spacing = 10, .align = Align::Start}, [=] {
        avatar(mine ? mail.to : mail.from, 34);
        Column({.spacing = 3, .align = Align::Start}, [=] {
            Row({.spacing = 6}, [=] {
                Text(mine ? "To: " + mail.to : mail.from)
                   | Font{.weight = mail.unread ? Weight::Bold : Weight::Medium}
                   | MaxLines{1}
                   | kLeft;
                if (!mail.attachment.empty()) {
                    icon(assets::icons::paperclip, 12)
                       | Foreground{foreground::muted};
                }
                if (mail.starred) {
                    icon(assets::icons::star, 12)
                       | Foreground{kStar};
                }
                Text(mail.time)
                   | Font{.size = 11}
                   | Foreground{mail.unread ? foreground::accent : foreground::muted};
            });
            Text(mail.subject.empty() ? "No subject" : mail.subject)
               | Font{.weight = mail.unread ? Weight::Semibold : Weight::Regular}
               | MaxLines{1};
            std::string preview = mail.body.substr(0, mail.body.find("\n\n", 40));
            std::ranges::replace(preview, '\n', ' ');
            Text(preview)
               | Font{.size = 12}
               | MaxLines{2}
               | Foreground{foreground::muted};
        });
    }) | kLeft;
});

/// The user can drag the whole card, and a right click on it opens a menu.
Chain card(Mailbox box, Mail const &mail, Chain row) {
    return std::move(row)
         | Overlay{{Align::Start, Align::Center}, [=] {
                       if (mail.unread) {
                           Fill(Capsule{}, foreground::accent)
                              | Frame{4, 28};
                       }
                   }}
         | Draggable{MailId{mail.id}}
         | ContextMenu{[=] {
               MenuItem(mail.unread ? "Mark as read" : "Mark as unread", [=] { box.toggle_unread(mail.id); });
               MenuItem("Star", [=] { box.toggle_star(mail.id); }, {.checked = mail.starred});
               MenuDivider();
               MenuItem("Archive", [=] { box.put(mail.id, Folder::Archive); }, {.disabled = mail.folder != Folder::Inbox});
               MenuItem("Move to Trash", [=] { box.put(mail.id, Folder::Trash); }, {.disabled = mail.folder == Folder::Trash});
           }};
}

} // namespace

Component const mail_list([](Mailbox box, Folder folder) {
    std::vector<Mail> const mails = box.in(folder);
    std::vector<int> ids;
    for (Mail const &mail : mails) {
        ids.push_back(mail.id);
    }
    auto const rows = std::make_shared<std::vector<Mail> const>(mails); // the rows share one copy
    auto const find = [=](int id) -> Mail const & { return *std::ranges::find(*rows, id, &Mail::id); };

    Column([=] {
        Row({.spacing = 8}, [=] {
            icon(assets::icons::search, 14)
               | Foreground{foreground::muted};
            TextField(box.search, {.placeholder = "Search this folder"});
        }) | Padding{10, 7}
           | Background{[] { Fill(RoundedRectangle{9}, background::field); }}
           | Padding{12, 0, 12, 10};
        if (ids.empty()) {
            Text("No messages here")
               | Foreground{foreground::muted}
               | Frame{kInfinity, kInfinity};
        } else {
            List(ids, {box.open(), [=](int id) { box.show(id); }}, [=](int id) { mail_row(find(id)); },
                 {.spacing = 6, .padding = {12, 0, 12, 12}, .around_row = [=](int id, Chain row) { return card(box, find(id), std::move(row)); }})
               | mail_rows;
        }
    }) | NavigationTitle{std::ranges::find(kFolders, folder, &FolderInfo::folder)->name}
       | NavigationActions{[=] {
             Text(std::to_string(ids.size()))
                | Foreground{foreground::muted};
             icon_button(assets::icons::list_filter, "Show only unread messages", *box.only_unread, [=] { box.only_unread = !*box.only_unread; });
         }};
});

} // namespace mail

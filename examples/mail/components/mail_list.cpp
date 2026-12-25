#include "components/mail_list.hpp"

#include "assets.hpp"
#include "components/avatar.hpp"
#include "components/icon.hpp"
#include "components/icon_button.hpp"
#include "theme.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace mail {

namespace {

Component const mail_row([](Mailbox box, Mail mail) {
    State hovered{false};
    bool const selected = *box.open == mail.id;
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
    }) | kLeft
       | Padding{12, 10}
       | Background{[=] {
             Fill(RoundedRectangle{12}, selected ? background::selected : *hovered ? background::hovered
                                                                                    : background::paper);
         }}
       | Overlay{{Align::Start, Align::Center}, [=] {
                     if (mail.unread) {
                         Fill(Capsule{}, foreground::accent)
                            | Frame{4, 28};
                     }
                 }}
       | OnClick{[=] { box.show(mail.id); }}
       | Hovered{hovered}
       | Draggable{MailId{mail.id}}
       | ContextMenu{[=] {
             MenuItem(mail.unread ? "Mark as read" : "Mark as unread", [=] { box.toggle_unread(mail.id); });
             MenuItem("Star", [=] { box.toggle_star(mail.id); }, {.checked = mail.starred});
             MenuDivider();
             MenuItem("Archive", [=] { box.put(mail.id, Folder::Archive); }, {.disabled = mail.folder != Folder::Inbox});
             MenuItem("Move to Trash", [=] { box.put(mail.id, Folder::Trash); }, {.disabled = mail.folder == Folder::Trash});
         }};
});

} // namespace

Component const mail_list([](Mailbox box) {
    auto const mails = std::make_shared<std::vector<Mail> const>(box.visible()); // the rows share one copy
    auto const info = std::ranges::find(kFolders, *box.folder, &FolderInfo::folder);

    Column([=] {
        bool const hidden = *box.sidebar_hidden; // the window buttons are here then
        double const buttons = window_metrics.current().buttons.width_at(Align::Start);
        WindowDragBox({.window_buttons = hidden ? std::optional(Alignment{Align::Start, Align::Center}) : std::nullopt}, [=] {
            Row({.spacing = 8}, [=] {
                icon_button(assets::icons::panel_left, hidden ? "Show the sidebar" : "Hide the sidebar", false, [=] { box.sidebar_hidden = !hidden; });
                Text(info->name)
                   | Font{.size = 17, .weight = Weight::Bold};
                Text(std::to_string(mails->size()))
                   | Foreground{foreground::muted};
                Spacer();
                icon_button(assets::icons::list_filter, "Show only unread messages", *box.only_unread, [=] { box.only_unread = !*box.only_unread; });
            }) | Padding{hidden ? std::max(12.0, buttons) : 12, 0, 12, 0};
        }) | Frame{.height = 52};
        Row({.spacing = 8}, [=] {
            icon(assets::icons::search, 14)
               | Foreground{foreground::muted};
            TextField(box.search, {.placeholder = "Search this folder"});
        }) | Padding{10, 7}
           | Background{[] { Fill(RoundedRectangle{9}, background::field); }}
           | Padding{12, 0, 12, 10};
        if (mails->empty()) {
            Text("No messages here")
               | Foreground{foreground::muted}
               | Frame{kInfinity, kInfinity};
        } else {
            Scroll([=] {
                LazyColumn(
                    mails->size(),
                    [=](std::size_t i) { return static_cast<std::size_t>((*mails)[i].id); },
                    [=](std::size_t i) { mail_row(box, (*mails)[i]); },
                    {.spacing = 6})
                   | Padding{12, 0, 12, 12};
            });
        }
    }) | Frame{.width = kInfinity}
       | Background{background::list}
       | OnKey{[=](KeyPress const &press) {
             if (press.key != kUpKey && press.key != kDownKey) {
                 return false;
             }
             box.move(press.key == kDownKey ? 1 : -1);
             return true;
         }};
});

} // namespace mail

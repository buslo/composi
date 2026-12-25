#include "components/reader.hpp"

#include "assets.hpp"
#include "components/avatar.hpp"
#include "components/icon.hpp"
#include "components/icon_button.hpp"
#include "theme.hpp"

#include "compose/ui/widgets.hpp"

#include "compose/composition/component.hpp"

#include <optional>

namespace mail {

namespace {

Component const reader_bar([](Mailbox box, Mail mail) {
    WindowDragBox({.window_buttons = std::nullopt}, [=] {
        Row({.spacing = 4}, [=] {
            if (mail.folder == Folder::Drafts) {
                icon_button(assets::icons::file_pen, "Edit the draft", false, [=] { box.write(mail.to, mail.subject, mail.body, mail.attachment, mail.id); });
            } else {
                icon_button(assets::icons::reply, "Reply", false, [=] { box.reply(mail); });
            }
            icon_button(assets::icons::mail_open, "Mark as unread", mail.unread, [=] { box.toggle_unread(mail.id); });
            icon_button(assets::icons::star, "Star", mail.starred, [=] { box.toggle_star(mail.id); });
            Spacer();
            if (mail.folder == Folder::Inbox) {
                icon_button(assets::icons::archive, "Archive", false, [=] { box.put(mail.id, Folder::Archive); });
            }
            if (mail.folder == Folder::Trash || mail.folder == Folder::Archive) {
                // A message of the user goes back to its own folder.
                icon_button(assets::icons::undo_2, "Move back", false, [=] { box.put(mail.id, mail.from == "Me" ? Folder::Sent : Folder::Inbox); });
            }
            if (mail.folder != Folder::Trash) {
                icon_button(assets::icons::trash_2, "Move to Trash", false, [=] { box.put(mail.id, Folder::Trash); });
            }
        }) | Padding{20, 0};
    }) | Frame{.height = 52};
});

Component const mail_text([](Mail mail) {
    Scroll([=] {
        Column({.spacing = 18, .align = Align::Start}, [=] {
            Text(mail.subject.empty() ? "No subject" : mail.subject)
               | Font{.size = 24, .weight = Weight::Bold};
            Row({.spacing = 12}, [=] {
                avatar(mail.from, 40);
                Column({.spacing = 2, .align = Align::Start}, [=] {
                    Text(mail.from)
                       | Font{.size = 14, .weight = Weight::Semibold};
                    Text("To: " + mail.to)
                       | Font{.size = 12}
                       | Foreground{foreground::muted};
                }) | kLeft;
                Text(mail.time)
                   | Font{.size = 12}
                   | Foreground{foreground::muted};
            });
            Fill(Rectangle{}, background::line)
               | Frame{.height = 1};
            Text(mail.body)
               | Font{.size = 14}
               | ContextMenu{[=] {
                     MenuItem("Copy the text", [=] { clipboard::set_text(mail.body); });
                     MenuItem("Copy the address", [=] { clipboard::set_text(mail.from == "Me" ? mail.to : mail.from); });
                 }};
            if (!mail.attachment.empty()) {
                Row({.spacing = 8}, [=] {
                    icon(assets::icons::paperclip, 14)
                       | Foreground{foreground::accent};
                    Text(mail.attachment)
                       | Font{.weight = Weight::Medium};
                }) | Padding{12, 9}
                   | Background{[] { Fill(RoundedRectangle{9}, background::field); }};
            }
        }) | Frame{.width = kInfinity, .max_width = 680, .align = {Align::Start, Align::Start}}
           | Padding{32, 16, 32, 32}
           | kLeft;
    });
});

} // namespace

Component const reader([](Mailbox box) {
    std::optional<Mail> const mail = box.current();

    Column([=] {
        if (mail) {
            reader_bar(box, *mail);
            Keyed(mail->id, mail_text, *mail); // each message starts at its top
        } else {
            WindowDragBox({.window_buttons = std::nullopt})
               | Frame{.height = 52};
            Column({.spacing = 12}, [] {
                icon(assets::icons::mail_open, 40);
                Text("Select a message to read it")
                   | Font{.size = 14};
            }) | Foreground{foreground::muted}
               | Frame{kInfinity, kInfinity};
        }
    }) | Background{background::paper};
});

} // namespace mail

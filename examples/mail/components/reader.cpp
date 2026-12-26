#include "components/reader.hpp"

#include "assets.hpp"
#include "components/avatar.hpp"
#include "components/icon.hpp"
#include "components/problem_page.hpp"
#include "theme.hpp"

#include "composi/query/query.hpp"
#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

#include <vector>

namespace mail {

namespace {

std::vector<ToolbarItem> actions_of(Mailbox box,
                                    Mail const &mail) {
    std::vector<ToolbarItem> items;
    if (mail.folder == Folder::Drafts) {
        items.push_back({
            .title = "Edit the draft",
            .icon = assets::icons::file_pen,
            .action = [=] {
                box.write(
                   mail.to,
                   mail.subject,
                   mail.body,
                   mail.attachment,
                   mail.id);
            },
        });
    } else {
        items.push_back({
            .title = "Reply",
            .icon = assets::icons::reply,
            .action = [=] {
                box.reply(mail);
            },
        });
    }
    if (mail.folder == Folder::Inbox) {
        items.push_back({
            .title = "Archive",
            .icon = assets::icons::archive,
            .action = [=] {
                box.put({mail.id, mail.folder}, Folder::Archive);
            },
            .shortcut = Shortcut{"e"},
        });
    }
    if (mail.folder == Folder::Trash || mail.folder == Folder::Archive) {
        // A message of the user goes back to its own folder.
        items.push_back({
            .title = "Move back",
            .icon = assets::icons::undo_2,
            .action = [=] {
                box.put(
                   {mail.id, mail.folder},
                   mail.from == "Me" ? Folder::Sent : Folder::Inbox);
            },
        });
    }
    if (mail.folder != Folder::Trash) {
        items.push_back({
            .title = "Move to Trash",
            .icon = assets::icons::trash_2,
            .action = [=] {
                box.put({mail.id, mail.folder}, Folder::Trash);
            },
        });
    }
    items.push_back({
        .title = "Star",
        .icon = assets::icons::star,
        .action = [=] {
            box.toggle_star(mail);
        },
        .active = mail.starred,
    });
    items.push_back({
        .title = "Mark as unread",
        .icon = assets::icons::mail_open,
        .action = [=] {
            box.toggle_unread(mail);
        },
        .active = mail.unread,
    });
    return items;
}

Component const mail_text([](Mail mail) {
    Scroll([=] {
        Column(
           {
               .spacing = 18,
               .align = Align::Start,
           },
           [=] {
               Text(mail.subject.empty() ? "No subject" : mail.subject)
                  | Font{
                      .size = 24,
                      .weight = Weight::Bold,
                  };
               Row({.spacing = 12}, [=] {
                   avatar(mail.from, 40);
                   Column(
                      {
                          .spacing = 2,
                          .align = Align::Start,
                      },
                      [=] {
                          Text(mail.from)
                             | Font{
                                 .size = 14,
                                 .weight = Weight::Semibold,
                             };
                          Text("To: " + mail.to)
                             | Font{.size = 12}
                             | Foreground{foreground::muted};
                      })
                      | kLeft
                      | ContextMenu{[=] {
                            MenuItem("Copy the address", [=] {
                                clipboard::set_text(mail.from == "Me" ? mail.to : mail.from);
                            });
                        }};
                   Text(mail.time)
                      | Font{.size = 12}
                      | Foreground{foreground::muted};
               });
               Fill(Rectangle{}, background::line)
                  | Frame{.height = 1};
               SelectableText(mail.body)
                  | Font{.size = 14};
               if (!mail.attachment.empty()) {
                   Row({.spacing = 8}, [=] {
                       icon(assets::icons::paperclip, 14)
                          | Foreground{foreground::accent};
                       Text(mail.attachment)
                          | Font{.weight = Weight::Medium};
                   }) | Padding{12, 9}
                      | Background{[] {
                            Fill(RoundedRectangle{9}, background::field);
                        }};
               }
           })
           | Frame{
               .width = kInfinity,
               .max_width = 680,
               .align = {Align::Start, Align::Start},
           }
           | Padding{32, 16, 32, 32}
           | kLeft;
    });
});

} // namespace

Component const reader([](Mailbox box,
                          int id) {
    Query<GetMail> const mail{id};
    auto const value = mail.value();

    Column([=] {
        if (!value) {
            mail.match({
                {when::loading, [] {
                     Spinner() | Frame{kInfinity, kInfinity};
                 }},
                {when::failure, [=](Failure const &failure) {
                     problem_page(failure.message(), mail.reload);
                 }},
            });
            return;
        }
        if (auto const failure = mail.failure()) {
            problem_bar(failure->message(), mail.reload);
        }
        mail_text(*value);
    }) | Toolbar{value ? actions_of(box, *value) : std::vector<ToolbarItem>{}};
});

Component const no_mail([] {
    Column([] {
        WindowDragBox({.window_buttons = std::nullopt})
           | Frame{.height = 52};
        Column({.spacing = 12}, [] {
            icon(assets::icons::mail_open, 40);
            Text("Select a message to read it")
               | Font{.size = 14};
        }) | Foreground{foreground::muted}
           | Frame{kInfinity, kInfinity};
    }) | Background{background::paper};
});

} // namespace mail

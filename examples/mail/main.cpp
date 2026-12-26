// Heron, a mail window with folders, a message list, and a reader. Run it with `pnpm example:mail`.
// A narrow window shows the folders, the messages, and the reader as one stack.
// It also has an icon in the menu bar, or in the taskbar on Windows. The app thus stays alive after its window closes.
// Its server is in memory, so a sent message only goes to the Sent folder. The menu "Server" stops the answers.
#include "assets.hpp"
#include "mailbox.hpp"
#include "screens/mail_screen.hpp"
#include "screens/tray_screen.hpp"
#include "server.hpp"

#include "composi/query/mutation.hpp"
#include "composi/query/paged_query.hpp"
#include "composi/query/query.hpp"
#include "composi/ui/run.hpp"
#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/remember.hpp"

#include <memory>
#include <optional>
#include <string>

using namespace composi;
using namespace composi::ui;
using namespace mail;

namespace {

Component const mail_app([](std::shared_ptr<Server> server) {
    Mutation<ChangeMail> const change;
    Mutation<ReceiveMail> const receive;
    Mailbox const box = remember([=] {
        Mailbox const all{
            .server = server,
            .change = change,
            .receive = receive,
        };
        all.path.select(MailList{Folder::Inbox});
        server->offline = all.offline.peek();
        return all;
    });

    // The same data as in the window, for the menu. The cache has it, so there is no second request.
    PagedQuery<ListMails> const list{box.input_for(box.folder().value_or(Folder::Inbox))};
    Query<CountMails> const counts;
    int const unread = counts.value() ? counts.value()->front() : 0; // of the inbox
    std::shared_ptr<Mail const> mail;
    if (std::optional<int> const id = box.open()) {
        mail = Query<GetMail>{*id}.value();
    }

    MenuBar([=] {
        SubMenu("View", [=] {
            MenuItem(
               *box.sidebar_hidden ? "Show the sidebar" : "Hide the sidebar",
               [=] {
                   box.sidebar_hidden = !*box.sidebar_hidden;
               },
               {.shortcut = Shortcut{
                    .key = "s",
                    .control = true,
                }});
        });
        SubMenu("Message", [=] {
            auto const move = [=](int step) {
                if (auto const mails = list.value()) {
                    box.move(box.visible(*mails), step);
                }
            };
            MenuItem(
               "New message",
               [=] {
                   box.write();
               },
               {.shortcut = Shortcut{"n"}});
            MenuItem(
               "Reply",
               [=] {
                   box.reply(*mail);
               },
               {
                   .shortcut = Shortcut{"r"},
                   .disabled = !mail || mail->folder == Folder::Drafts,
               });
            MenuDivider();
            MenuItem(
               "Next message",
               [=] {
                   move(1);
               },
               {.shortcut = Shortcut{"j"}});
            MenuItem(
               "Previous message",
               [=] {
                   move(-1);
               },
               {.shortcut = Shortcut{"k"}});
        });
        SubMenu("Server", [=] {
            MenuItem(
               "Offline",
               [=] {
                   box.set_offline(!*box.offline);
               },
               {.checked = *box.offline}); // shows what the app does with an error
            MenuItem("Receive a message", [=] {
                box.receive_mail();
            });
        });
    });

    SystemTray(
       {
           .icon = assets::icons::mail,
           .title = unread > 0 ? std::to_string(unread) : "",
           .tooltip = "Heron",
           .open = box.tray_open,
           .menu = [=] {
               MenuItem("Open Heron", [=] {
                   box.open_window();
               });
               MenuItem("New message", [=] {
                   box.open_window();
                   box.write();
               });
               MenuDivider();
               MenuItem("Quit", quit);
           },
       },
       [=] {
           tray_screen(box);
       });

    OnOpenLink([=](Url const &url) {
        box.open_link(url);
    });
    OnReopen([=] {
        box.open_window();
    });

    // ⌃⌥M opens and closes the small window from any app.
    GlobalShortcut(
       {
           .key = "m",
           .command = false,
           .option = true,
           .control = true,
       },
       [=] {
           box.tray_open = !*box.tray_open;
       });

    if (*box.window_open) {
        Window(
           {
               .title = "Heron",
               .width = 1140,
               .height = 720,
               .min_width = 320,
               .min_height = 480,
               .title_bar = false,
               .place = box.window_place,
               .on_close = [=] {
                   box.window_open = false;
               },
           },
           [=] {
               mail_screen(box);
           });
    }
});

} // namespace

int main() {
    auto const server = std::make_shared<Server>();
    QueryClient const client{
        server,
        {.folder = app_data_folder() / "example.heron" / "cache"},
    };
    return run([=] {
        ProvideQueries(client, [=] {
            mail_app(server);
        });
    });
}

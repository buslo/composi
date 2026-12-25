// Heron, a mail window with folders, a message list, and a reader. Run it with `pnpm example:mail`.
// A narrow window shows the folders, the messages, and the reader as one stack.
// It has no server, so a sent message only goes to the Sent folder.
#include "model.hpp"
#include "screens/mail_screen.hpp"

#include "composi/ui/run.hpp"
#include "composi/ui/widgets.hpp"

#include "composi/reactive/remember.hpp"

#include <optional>

using namespace composi;
using namespace composi::ui;
using namespace mail;

int main() {
    return run([] {
        Mailbox const box = remember([] {
            Mailbox const all;
            all.path.select(MailList{Folder::Inbox});
            return all;
        });

        MenuBar([=] {
            SubMenu("View", [=] {
                MenuItem(*box.sidebar_hidden ? "Show the sidebar" : "Hide the sidebar", [=] { box.sidebar_hidden = !*box.sidebar_hidden; }, {.shortcut = Shortcut{.key = "s", .control = true}});
            });
            SubMenu("Message", [=] {
                std::optional<Mail> const mail = box.current();
                MenuItem("New message", [=] { box.write(); }, {.shortcut = Shortcut{"n"}});
                MenuItem("Reply", [=] { box.reply(*mail); }, {.shortcut = Shortcut{"r"}, .disabled = !mail || mail->folder == Folder::Drafts});
                MenuDivider();
                MenuItem("Next message", [=] { box.move(1); }, {.shortcut = Shortcut{"j"}});
                MenuItem("Previous message", [=] { box.move(-1); }, {.shortcut = Shortcut{"k"}});
            });
        });

        Window({
                   .title = "Heron",
                   .width = 1140,
                   .height = 720,
                   .min_width = 400,
                   .min_height = 480,
                   .title_bar = false,
               },
               [=] {
                   mail_screen(box);
               });
    });
}

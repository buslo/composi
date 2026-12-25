// Heron, a mail window with folders, a message list, and a reader. Run it with `pnpm example:mail`.
// It has no server, so a sent message only goes to the Sent folder.
#include "model.hpp"
#include "screens/mail_screen.hpp"

#include "compose/appkit/run.hpp"
#include "compose/appkit/widgets.hpp"

#include "compose/reactive/remember.hpp"

#include <optional>

using namespace compose;
using namespace compose::appkit;
using namespace mail;

int main() {
    return run([] {
        Mailbox const box = remember([] { return Mailbox{}; });

        MenuBar([=] {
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
                   .min_width = 900,
                   .min_height = 480,
                   .title_bar = false,
               },
               [=] {
                   mail_screen(box);
               });
    });
}

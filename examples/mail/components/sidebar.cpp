#include "components/sidebar.hpp"

#include "assets.hpp"
#include "components/icon.hpp"
#include "components/icon_button.hpp"
#include "theme.hpp"

#include "compose/ui/widgets.hpp"

#include "compose/composition/component.hpp"
#include "compose/reactive/state.hpp"

#include <algorithm>
#include <string>

namespace mail {

namespace {

Component const folder_row([](Mailbox box, FolderInfo info) {
    State hovered{false};
    State over{false}; // a message is above the folder
    bool const can_take = info.folder == Folder::Inbox || info.folder == Folder::Archive || info.folder == Folder::Trash;
    bool const selected = *box.folder == info.folder;
    auto const count = std::ranges::count_if(*box.mails, [=](Mail const &mail) {
        return mail.folder == info.folder && (mail.unread || info.folder == Folder::Drafts);
    });

    Chain row = Row({.spacing = 10}, [=] {
        icon(info.icon, 16)
           | Foreground{selected ? foreground::accent : foreground::muted};
        Text(info.name)
           | Font{.weight = selected ? Weight::Semibold : Weight::Medium};
        Spacer();
        if (count > 0) {
            Text(std::to_string(count))
               | Font{.size = 11, .weight = Weight::Semibold}
               | Foreground{foreground::muted};
        }
    }) | Padding{10, 8}
       | Background{[=] {
             if (selected || *hovered) {
                 Fill(RoundedRectangle{9}, selected ? background::selected : background::hovered);
             }
             if (*over) {
                 Fill(RoundedRectangle{9}, background::selected, Border{foreground::accent, 2});
             }
         }}
       | OnClick{[=] { box.show_folder(info.folder); }}
       | Hovered{hovered};
    if (can_take) {
        std::move(row) | DropTarget<MailId>{[=](MailId id) { box.put(id.value, info.folder); }, over};
    }
});

} // namespace

Component const sidebar([](Mailbox box) {
    Column([=] {
        WindowDragBox()
           | Frame{.height = 52};
        Column({.spacing = 2}, [=] {
            Row({.spacing = 8}, [=] {
                icon(assets::icons::square_pen, 16);
                Text("New message")
                   | Font{.weight = Weight::Semibold};
            }) | Foreground{kWhite}
               | Frame{.width = kInfinity, .height = 36}
               | Background{[] { Fill(RoundedRectangle{10}, rgb(0x0f766e)); }}
               | OnClick{[=] { box.write(); }}
               | Padding{0, 0, 0, 14};
            for (FolderInfo const &info : kFolders) {
                Keyed(static_cast<int>(info.folder), folder_row, box, info);
            }
        }) | Padding{12, 4};
        Spacer();
        Row([=] {
            Text(kMe)
               | Font{.size = 11}
               | MaxLines{1}
               | Foreground{foreground::muted};
            Spacer();
            icon_button(*box.dark ? assets::icons::sun : assets::icons::moon, *box.dark ? "Light theme" : "Dark theme", false, [=] { box.dark = !*box.dark; });
        }) | Padding{16, 10};
    }) | Frame{.width = kInfinity}
       | Background{background::sidebar};
});

} // namespace mail

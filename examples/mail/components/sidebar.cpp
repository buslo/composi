#include "components/sidebar.hpp"

#include "assets.hpp"
#include "components/icon.hpp"
#include "components/icon_button.hpp"
#include "theme.hpp"

#include "composi/query/preload.hpp"
#include "composi/query/query.hpp"
#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace mail {

namespace {

Component const folder_row([](Mailbox box,
                              FolderInfo info) {
    Query<CountMails> const counts; // all rows share one request
    auto const all = counts.value();
    int const count = all ? (*all)[static_cast<std::size_t>(std::ranges::find(kFolders, info.folder, &FolderInfo::folder) - kFolders.begin())] : 0;

    Row({.spacing = 10}, [=] {
        icon(info.icon, 16)
           | Foreground{box.folder() == info.folder ? foreground::accent : foreground::muted};
        Text(info.name);
        Spacer();
        if (count > 0) {
            Text(std::to_string(count))
               | Font{
                   .size = 11,
                   .weight = Weight::Semibold,
               }
               | Foreground{foreground::muted};
        }
    });
});

/// The user can drop a message on a folder.
Chain drop_row(Mailbox box,
               Folder folder,
               Chain row) {
    State over{false}; // a message is above the folder
    if (folder != Folder::Inbox && folder != Folder::Archive && folder != Folder::Trash) {
        return row;
    }
    return std::move(row)
           | Overlay{[=] {
                 if (*over) {
                     Fill(
                        RoundedRectangle{9},
                        background::hovered,
                        Border{foreground::accent, 2});
                 }
             }}
           | DropTarget<MailId>{
               [=](MailId const &mail) {
                   box.put(mail, folder);
               },
               over};
}

} // namespace

Component const sidebar([](Mailbox box) {
    Preload<ListMails> const preload;
    std::vector<Folder> folders;
    for (FolderInfo const &info : kFolders) {
        folders.push_back(info.folder);
    }

    Column([=] {
        Row({.spacing = 8}, [=] {
            icon(assets::icons::square_pen, 16);
            Text("New message")
               | Font{.weight = Weight::Semibold};
        }) | Foreground{kWhite}
           | Frame{
               .width = kInfinity,
               .height = 36,
           }
           | Background{[] {
                 Fill(RoundedRectangle{10}, kAccent);
             }}
           | OnClick{[=] {
                 box.write();
             }}
           | Padding{12, 4, 12, 10};
        List(
           folders,
           {box.folder(), [=](Folder folder) {
                box.path.select(MailList{folder});
            }},
           [=](Folder folder) {
               folder_row(box, *std::ranges::find(
                                  kFolders,
                                  folder,
                                  &FolderInfo::folder));
           },
           {
               .spacing = 2,
               .padding = {12, 4},
               .around_row = [=](Folder folder, Chain row) {
                   return drop_row(
                             box,
                             folder,
                             std::move(row))
                          | OnHover{[=] {
                                preload(box.input_for(folder));
                            }};
               },
           })
           | folder_rows;
        Row([=] {
            Text(kMe)
               | Font{.size = 11}
               | MaxLines{1}
               | Foreground{foreground::muted};
            Spacer();
            icon_button(
               box.is_dark() ? assets::icons::sun : assets::icons::moon,
               box.is_dark() ? "Light theme" : "Dark theme",
               false,
               [=, dark = box.is_dark()] {
                   box.theme = dark ? Appearance::Light : Appearance::Dark;
               });
        }) | Padding{16, 10};
    });
});

} // namespace mail

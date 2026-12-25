#include "screens/folder_list.hpp"

#include "style.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

#include <string>
#include <vector>

namespace notes {

Component const folder_list([](Notebook book) {
    std::vector<Folder> all;
    for (FolderInfo const &info : kFolders) {
        all.push_back(info.folder);
    }

    // A click opens the folder in place of the one that is open now.
    List(
       all,
       {book.open_folder(), [=](Folder folder) {
            book.path.select(NoteList{folder});
        }},
       [=](Folder folder) {
           FolderInfo const &info = folder_info(folder);
           Row({.spacing = 9}, [=] {
               Image(info.icon, Fit::Contain)
                  | Frame{16, 16}
                  | Foreground{*info.color};
               Text(info.name)
                  | MaxLines{1};
               Spacer();
               Text(std::to_string(book.in(folder).size()))
                  | Font{.size = 12}
                  | Foreground{foreground::muted};
           });
       },
       {
           .spacing = 2,
           .padding = {10, 4},
       })
       | sidebar_rows
       | NavigationTitle{"Folders"};
});

} // namespace notes

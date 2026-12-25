#include "screens/folder_list.hpp"

#include "style.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"

#include <string>

namespace notes {

namespace {

Component const folder_row([](Notebook book, FolderInfo info, bool selected) {
    State hovered{false};

    Row({.spacing = 9}, [=] {
        Image(info.icon, Fit::Contain)
           | Frame{16, 16}
           | Foreground{*info.color};
        Text(info.name)
           | Font{.weight = selected ? Weight::Semibold : Weight::Medium}
           | MaxLines{1};
        Spacer();
        Text(std::to_string(book.in(info.folder).size()))
           | Font{.size = 12}
           | Foreground{foreground::muted};
    }) | Padding{10, 8}
       | Background{[=] {
             if (selected || *hovered) {
                 Fill(RoundedRectangle{9}, selected ? background::selected : background::hovered);
             }
         }}
       | OnClick{[=] { book.path.select(NoteList{info.folder}); }} // in place of the folder that is open now
       | Hovered{hovered}
       | Accessibility{.role = Role::Button, .label = info.name, .selected = selected};
});

} // namespace

Component const folder_list([](Notebook book) {
    auto const open = book.open_folder();

    Column({.spacing = 2}, [=] {
        for (FolderInfo const &info : kFolders) {
            folder_row(book, info, open == info.folder);
        }
        Spacer();
    }) | Padding{10, 4}
       | NavigationTitle{"Folders"};
});

} // namespace notes

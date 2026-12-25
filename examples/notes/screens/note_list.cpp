#include "screens/note_list.hpp"

#include "assets.hpp"
#include "components/empty_page.hpp"
#include "style.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace notes {

namespace {

/// The lines of a text in one line, without the empty ones.
std::string preview_of(std::string const &text) {
    std::istringstream lines{text};
    std::string all;
    for (std::string line; std::getline(lines, line);) {
        if (!line.empty()) {
            all += (all.empty() ? "" : " · ") + line;
        }
    }
    return all;
}

Component const note_card([](Note note,
                             bool shows_folder) {
    FolderInfo const &folder = folder_info(note.folder);
    std::string const title = (*note.title).empty() ? "Untitled" : *note.title;
    std::string const preview = preview_of(*note.body);

    Column({.spacing = 5}, [=] {
        Row({.spacing = 8}, [=] {
            Text(title)
               | Font{
                   .size = 15,
                   .weight = Weight::Semibold,
               }
               | MaxLines{1}
               | kLeft;
            if (*note.starred) {
                Image(assets::icons::star_filled, Fit::Contain)
                   | Frame{14, 14}
                   | Foreground{foreground::star};
            }
        });
        if (!preview.empty()) {
            Text(preview)
               | Foreground{foreground::muted}
               | MaxLines{2}
               | kLeft;
        }
        if (shows_folder) {
            Row({.spacing = 6}, [=] {
                Image(folder.icon, Fit::Contain)
                   | Frame{13, 13};
                Text(folder.name)
                   | Font{
                       .size = 12,
                       .weight = Weight::Medium,
                   }
                   | kLeft;
            }) | Foreground{*folder.color}
               | Padding{0, 4, 0, 0};
        }
    });
});

Chain with_menu(Notebook book,
                Note const &note,
                Chain row) {
    return std::move(row)
           | ContextMenu{[=] {
                 MenuItem(
                    "Star",
                    [=] {
                        note.starred = !*note.starred;
                    },
                    {.checked = *note.starred});
                 MenuItem("Delete", [=] {
                     book.remove(note.id);
                 });
             }};
}

} // namespace

Component const note_list([](Notebook book,
                             Folder folder) {
    std::vector<Note> const found = book.found_in(folder);
    FolderInfo const &info = folder_info(folder);

    Box([=] {
        if (found.empty()) {
            empty_page(
               info.icon,
               !(*book.search).empty() ? "Nothing found" : folder == Folder::Starred ? "Star a note to find it here"
                                                                                     : "No notes here yet");
        } else {
            std::vector<int> ids;
            for (Note const &note : found) {
                ids.push_back(note.id);
            }
            List(
               ids,
               {book.open_note(), [=](int id) {
                    book.path.select_on(NoteList{folder}, OpenNote{id});
                }},
               [=](int id) {
                   if (auto const note = book.find(id)) {
                       note_card(*note, folder != note->folder);
                   }
               },
               {
                   .spacing = 10,
                   .padding = {20, 4, 20, 20},
                   .around_row = [=](int id, Chain row) {
                       auto const note = book.find(id);
                       return note ? with_menu(book, *note, std::move(row)) : std::move(row);
                   },
               })
               | card_rows;
        }
    })
       | NavigationTitle{[&info] {
             Image(info.icon, Fit::Contain)
                | Frame{16, 16}
                | Foreground{*info.color};
             Text(info.name);
         }}
       | Toolbar{{
           {
               .title = "New note",
               .icon = assets::icons::square_pen,
               .action = [=] {
                   book.path.select_on(NoteList{folder}, NewNote{folder});
               },
           },
       }}
       | Searchable{book.search, {.placeholder = "Search the notes"}};
});

} // namespace notes

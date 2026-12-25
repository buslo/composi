#include "screens/note_list.hpp"

#include "assets.hpp"
#include "components/empty_page.hpp"
#include "components/icon_button.hpp"
#include "style.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"

#include <cstddef>
#include <sstream>
#include <string>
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

Component const note_card([](Notebook book, Note note, bool shows_folder) {
    State hovered{false};
    FolderInfo const &folder = folder_info(note.folder);
    std::string const title = (*note.title).empty() ? "Untitled" : *note.title;
    std::string const preview = preview_of(*note.body);

    Column({.spacing = 5}, [=] {
        Row({.spacing = 8}, [=] {
            Text(title)
               | Font{.size = 15, .weight = Weight::Semibold}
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
                   | Font{.size = 12, .weight = Weight::Medium}
                   | kLeft;
            }) | Foreground{*folder.color}
               | Padding{0, 4, 0, 0};
        }
    }) | Padding{16, 13}
       | Background{[=] {
             Fill(RoundedRectangle{12}, background::card, Border{*hovered ? *folder.color : background::line});
         }}
       | OnClick{[=] { book.path.push(OpenNote{note.id}); }}
       | Hovered{hovered}
       | Accessibility{.role = Role::Button, .label = title}
       | ContextMenu{[=] {
             MenuItem("Star", [=] { note.starred = !*note.starred; }, {.checked = *note.starred});
             MenuItem("Delete", [=] { book.remove(note.id); });
         }};
});

} // namespace

Component const note_list([](Notebook book, Folder folder) {
    std::vector<Note> const found = book.in(folder);
    FolderInfo const &info = folder_info(folder);

    Box([=] {
        if (found.empty()) {
            empty_page(info.icon, folder == Folder::Starred ? "Star a note to find it here" : "No notes here yet");
        } else {
            Scroll([=] {
                LazyColumn(
                    found.size(),
                    [=](std::size_t i) { return static_cast<std::size_t>(found[i].id); },
                    [=](std::size_t i) { note_card(book, found[i], folder != found[i].folder); },
                    {.spacing = 10})
                   | Padding{20, 4, 20, 20};
            });
        }
    }) | NavigationTitle{info.name}
       | NavigationActions{[=] { icon_button(assets::icons::square_pen, "New note", false, [=] { book.path.push(NewNote{folder}); }); }};
});

} // namespace notes

#include "screens/note_editor.hpp"

#include "assets.hpp"
#include "style.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/effect.hpp"
#include "composi/reactive/state.hpp"

#include <iterator>
#include <optional>
#include <sstream>
#include <string>

namespace notes {

namespace {

/// Its own component, so a key in the text only draws this line again.
Component const note_info([](Note note) {
    FolderInfo const &folder = folder_info(note.folder);
    std::istringstream text{*note.body};
    auto const words = std::distance(std::istream_iterator<std::string>{text}, {});

    Row({.spacing = 6}, [=] {
        Row({.spacing = 6}, [=] {
            Image(folder.icon, Fit::Contain)
               | Frame{14, 14};
            Text(folder.name)
               | Font{.weight = Weight::Medium};
        }) | Foreground{*folder.color};
        Text("·  " + std::to_string(words) + (words == 1 ? " word" : " words"))
           | Foreground{foreground::muted};
    }) | Font{.size = 12}
       | kLeft;
});

} // namespace

Component const note_editor([](Notebook book,
                               int id) {
    std::optional<Note> const note = book.find(id);
    Effect([=] {
        book.last_open = id;
    }); // for the "Go" menu
    if (!note) {
        return;
    }

    // It takes no focus, so the arrow keys stay in the list of the notes.
    // It has no NavigationTitle, because the title is the first input.
    Column({.spacing = 8}, [=] {
        TextField(note->title, {.placeholder = "Title"})
           | Font{
               .size = 28,
               .weight = Weight::Bold,
           };
        note_info(*note);
        TextEditor(note->body, {.placeholder = "Write something"})
           | Font{.size = 15}
           | Padding{0, 12, 0, 0};
    }) | Padding{24, 8, 24, 16}
       | Frame{
           .width = kInfinity,
           .height = kInfinity,
           .max_width = 680,
       }
       | Frame{kInfinity, kInfinity}
       | Toolbar{{
           {
               .title = "Star",
               .icon = *note->starred ? assets::icons::star_filled : assets::icons::star,
               .action = [=] {
                   note->starred = !*note->starred;
               },
               .active = *note->starred,
           },
           {
               .title = "Delete",
               .icon = assets::icons::trash_2,
               .action = [=] {
                   book.remove(id);
               },
           },
       }};
});

} // namespace notes

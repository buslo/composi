// A notebook with folders, notes, and an editor, which shows the navigation. Run it with `pnpm example:notes`.
// A wide window has three columns: the folders, the notes, and the editor. Make it narrow, and they become two, and then one stack.
#include "assets.hpp"
#include "components/empty_page.hpp"
#include "components/title_bar.hpp"
#include "model.hpp"
#include "screens/folder_list.hpp"
#include "screens/new_note.hpp"
#include "screens/note_editor.hpp"
#include "screens/note_list.hpp"
#include "style.hpp"

#include "composi/ui/run.hpp"
#include "composi/ui/widgets.hpp"

#include "composi/reactive/remember.hpp"
#include "composi/reactive/state.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

using namespace composi;
using namespace composi::ui;
using namespace notes;

namespace {

void empty_column(std::string const &text) {
    Column([=] {
        page_edge();
        empty_page(assets::icons::notebook_text, text);
    });
}

} // namespace

int main() {
    return run([] {
        Notebook const book = remember([] {
            Notebook const all;
            all.path.select(NoteList{Folder::All});
            return all;
        });
        State transition{NavigationTransition::Slide};

        MenuBar([=] {
            SubMenu("Go", [=] {
                std::optional<int> const last = *book.last_open;
                std::optional<Note> const note = last ? book.find(*last) : std::nullopt;
                MenuItem(
                   "New note",
                   [=] {
                       book.start_note();
                   },
                   {.shortcut = Shortcut{"n"}});
                MenuItem(
                   "Last note",
                   [=] {
                       book.jump_to(*note);
                   },
                   {
                       .shortcut = Shortcut{"l"},
                       .disabled = !note,
                   });
                MenuDivider();
                MenuItem(
                   "Folders",
                   [=] {
                       book.path.clear();
                   },
                   {.shortcut = Shortcut{"0"}});
            });
            SubMenu("View", [=] {
                MenuItem(
                   "Sidebar",
                   [=] {
                       book.sidebar_hidden = !*book.sidebar_hidden;
                   },
                   {.checked = !*book.sidebar_hidden});
                MenuDivider();
                auto const theme = [=](std::string const &name, std::optional<Appearance> value) {
                    MenuItem(
                       name,
                       [=] {
                           book.theme = value;
                       },
                       {.checked = *book.theme == value});
                };
                theme("Same as the system", std::nullopt);
                theme("Light", Appearance::Light);
                theme("Dark", Appearance::Dark);
                MenuDivider();
                auto const item = [=](std::string const &name, NavigationTransition const &value) {
                    MenuItem(
                       name,
                       [=] {
                           transition = value;
                       },
                       {.checked = *transition == value});
                };
                item("Slide", NavigationTransition::Slide);
                item("Slide up", NavigationTransition::SlideUp);
                item("Fade", NavigationTransition::Fade);
                item("No motion", NavigationTransition::None);
            });
        });

        OnOpenFiles([=](std::vector<std::filesystem::path> const &files) {
            book.import(files);
        });

        Window(
           {
               .title = "Notebook",
               .width = 1000,
               .height = 600,
               .min_width = 360,
               .min_height = 320,
               .title_bar = false,
               .place = book.window_place,
           },
           [=] {
               NavigationSplitViewOptions const options{
                   .max = 280,
                   .hidden = *book.sidebar_hidden,
                   .list = NavigationListOptions{
                       .width = book.list_width,
                       .min = 240,
                   },
                   .placeholder = [] {
                       empty_column("Select a folder");
                   },
                   .detail_placeholder = [] {
                       empty_column("Select a note");
                   },
                   .line = background::line,
               };
               ProvideTheme(book.is_dark() ? kDark : kLight, [=] {
                   Column([=] {
                       title_bar(book);
                       NavigationSplitView(
                          book.path,
                          book.sidebar_width,
                          options,
                          {
                              [=](FolderList) {
                                  folder_list(book);
                              },
                              [=](NoteList const &route) {
                                  note_list(book, route.folder);
                              },
                              [=](OpenNote const &route) {
                                  note_editor(book, route.id);
                              },
                              [=](NewNote const &route) {
                                  new_note(book, route.folder);
                              },
                          })
                          | notebook_style.with(*transition)
                          | notebook_toolbar
                          | notebook_search;
                   }) | Foreground{foreground::ink}
                      | Background{background::page}
                      | Undoable{book.history};
               });
           });
    });
}

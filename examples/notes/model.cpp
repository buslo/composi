#include "model.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace notes {

FolderInfo const &folder_info(Folder folder) {
    return *std::ranges::find(
       kFolders,
       folder,
       &FolderInfo::folder);
}

namespace {

bool contains(std::string const &text,
              std::string const &wanted) {
    auto const lower = [](char c) {
        return std::tolower(static_cast<unsigned char>(c));
    };
    return wanted.empty() || !std::ranges::search(text, wanted, {}, lower, lower).empty();
}

} // namespace

std::vector<Note> sample_notes() {
    auto const note = [](int id,
                         Folder folder,
                         char const *title,
                         char const *body,
                         bool starred = false) {
        return Note{
            id,
            folder,
            State<std::string>{title},
            State<std::string>{body},
            State<bool>{starred},
        };
    };
    return {
        note(
           1,
           Folder::Ideas,
           "A bench for the garden",
           "Oak, 140 cm wide.\n\nPut it below the pear tree, because the sun is there in the evening.",
           true),
        note(
           2,
           Folder::Ideas,
           "Names for the boat",
           "Heron\nLittle Gull\nTuesday"),
        note(
           3,
           Folder::Recipes,
           "Tomato soup",
           "1 kg of tomatoes\n2 onions\n1 carrot\n\nPut everything in the oven for 40 minutes. Add 500 ml of water and mix it.",
           true),
        note(
           4,
           Folder::Recipes,
           "Bread",
           "500 g of flour\n350 g of water\n10 g of salt\n\nLet it rest for one night."),
        note(
           5,
           Folder::Recipes,
           "Pancakes",
           "Two eggs, 250 ml of milk, and 125 g of flour."),
        note(
           6,
           Folder::Trips,
           "Lake in autumn",
           "The first train leaves at 7:10.\n\nBring the warm jacket and the small camera."),
    };
}

std::vector<Note> Notebook::in(Folder folder) const {
    std::vector<Note> result;
    for (Note const &note : *notes) {
        if (folder == Folder::All || (folder == Folder::Starred ? *note.starred : note.folder == folder)) {
            result.push_back(note);
        }
    }
    return result;
}

std::vector<Note> Notebook::found_in(Folder folder) const {
    std::string const text = *search;
    std::vector<Note> result;
    for (Note const &note : in(folder)) {
        if (contains(*note.title, text) || contains(*note.body, text)) {
            result.push_back(note);
        }
    }
    return result;
}

std::optional<Note> Notebook::find(int id) const {
    for (Note const &note : *notes) {
        if (note.id == id) {
            return note;
        }
    }
    return std::nullopt;
}

std::optional<Folder> Notebook::open_folder() const {
    auto const routes = path.routes();
    auto const *list = routes.size() > 1 ? std::get_if<NoteList>(&routes[1]) : nullptr;
    return list != nullptr ? std::optional(list->folder) : std::nullopt;
}

std::optional<int> Notebook::open_note() const {
    auto const routes = path.routes();
    auto const *note = routes.size() > 2 ? std::get_if<OpenNote>(&routes[2]) : nullptr;
    return note != nullptr ? std::optional(note->id) : std::nullopt;
}

void Notebook::start_note() const {
    Folder const folder = open_folder().value_or(Folder::All);
    path.set({
        FolderList{},
        NoteList{folder},
        NewNote{folder},
    });
}

void Notebook::add(Folder folder,
                   std::string const &title,
                   std::string const &body) const {
    Note const note{
        *next_id,
        folder,
        State<std::string>{title},
        State<std::string>{body},
        State<bool>{false},
    };
    next_id = note.id + 1;
    path.set({FolderList{}, NoteList{folder}}); // an undo goes back to the list, and not to the empty form
    history.run(
       "New Note",
       {notes, path},
       [&] {
           std::vector<Note> all{note};
           for (Note const &old : *notes) {
               all.push_back(old);
           }
           notes = all;
           jump_to(note);
       });
}

void Notebook::import(std::vector<std::filesystem::path> const &files) const {
    for (std::filesystem::path const &file : files) {
        std::ifstream stream(file, std::ios::binary);
        std::string const text{std::istreambuf_iterator<char>(stream), {}};
        if (stream) {
            std::u8string const name = file.stem().u8string();
            add(
               Folder::Ideas,
               std::string(name.begin(), name.end()),
               text);
        }
    }
}

void Notebook::remove(int id) const {
    history.run(
       "Delete Note",
       {
           notes,
           path,
           last_open,
       },
       [&] {
           if (path.current() == Route{OpenNote{id}}) {
               path.pop();
           }
           if (*last_open == id) {
               last_open = std::nullopt;
           }
           std::vector<Note> rest; // a new list, because a State has no assignment of the handle
           for (Note const &note : *notes) {
               if (note.id != id) {
                   rest.push_back(note);
               }
           }
           notes = rest;
       });
}

void Notebook::jump_to(Note const &note) const {
    path.set({
        FolderList{},
        NoteList{note.folder},
        OpenNote{note.id},
    });
}

} // namespace notes

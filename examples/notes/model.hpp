#pragma once

#include "assets.hpp"
#include "style.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/reactive/state.hpp"

#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace notes {

using namespace composi;
using namespace composi::ui;

enum class Folder {
    All,     // each note
    Starred, // each note with a star
    Ideas,
    Recipes,
    Trips
};

struct FolderInfo {
    Folder folder;
    char const *name;
    char const *icon;
    ColorKey const *color;
};

inline constexpr std::array<FolderInfo, 5> kFolders{{
    {
        Folder::All,
        "All notes",
        assets::icons::inbox,
        &foreground::ink,
    },
    {
        Folder::Starred,
        "Starred",
        assets::icons::star,
        &foreground::star,
    },
    {
        Folder::Ideas,
        "Ideas",
        assets::icons::lightbulb,
        &folders::ideas,
    },
    {
        Folder::Recipes,
        "Recipes",
        assets::icons::cooking_pot,
        &folders::recipes,
    },
    {
        Folder::Trips,
        "Trips",
        assets::icons::map,
        &folders::trips,
    },
}};

FolderInfo const &folder_info(Folder folder);

/// Each part is a State, so an input can write to it directly. A copy shares the same State.
struct Note {
    int id;
    Folder folder;
    State<std::string> title;
    State<std::string> body;
    State<bool> starred;
    bool operator==(Note const &other) const {
        return id == other.id;
    }
};

// The routes. Each one is a screen, and holds only what the screen needs to find its content.
struct FolderList {
    bool operator==(FolderList const &) const = default;
};
struct NoteList {
    Folder folder;
    bool operator==(NoteList const &) const = default;
};
struct OpenNote {
    int id;
    bool operator==(OpenNote const &) const = default;
};
struct NewNote {
    Folder folder;
    bool operator==(NewNote const &) const = default;
};
using Route = std::variant<FolderList, NoteList, OpenNote, NewNote>;

std::vector<Note> sample_notes();

/// The state of the app. A copy shares the same State.
struct Notebook {
    SettingsStore settings{"example.notes"}; // the look of the window, for the next start
    State<std::string> window_place = settings.state("window", "");
    NavigationPath<Route> path{FolderList{}};
    State<std::vector<Note>> notes{sample_notes()};
    State<int> next_id{100};
    State<std::optional<int>> last_open{std::nullopt};
    State<bool> sidebar_hidden = settings.state("sidebar_hidden", false);
    State<std::string> search{""};
    UndoHistory history;
    State<double> sidebar_width = settings.state("sidebar_width", 210.0);
    State<double> list_width = settings.state("list_width", 300.0);
    State<std::optional<Appearance>> theme = settings.state("theme", std::optional<Appearance>{}); // nothing follows the system

    std::vector<Note> in(Folder folder) const;
    std::vector<Note> found_in(Folder folder) const; // only the ones with the text of the search
    std::optional<Note> find(int id) const;

    /// The mode that the window shows. Only for a component in a Window.
    bool is_dark() const {
        return (*theme).value_or(system_appearance.current()) == Appearance::Dark;
    }

    /// The folder next to the sidebar, or nothing while no folder is open.
    std::optional<Folder> open_folder() const;

    /// The note on top of the folder, or nothing.
    std::optional<int> open_note() const;

    /// Opens an empty note on top of the open folder, or of all notes.
    void start_note() const;

    /// Opens the new note in its folder.
    void add(Folder folder,
             std::string const &title,
             std::string const &body) const;
    void remove(int id) const;

    /// Makes a note from the text of each file, and opens the last one. The files do not change.
    void import(std::vector<std::filesystem::path> const &files) const;

    /// Goes to a note from each place in the app, with its folder below it.
    void jump_to(Note const &note) const;
};

} // namespace notes

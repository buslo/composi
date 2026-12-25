#pragma once

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

/// The dialogs of the system for a file. Call them from an action, such as a click or a MenuItem, and not in a component body:
///   Button("Open…", [=] {
///       open_file_dialog({.extensions = {"png", "jpg"}}, [=](std::vector<std::filesystem::path> files) { image = files[0]; });
///   });
/// The call returns at once. `on_choose` runs later on the main thread, and it does not run if the user cancels.
/// The dialog belongs to the active window, and blocks it.
namespace composi::ui {

/// What the user can choose in an open dialog.
enum class FileDialogKind {
    Files,
    Folders
};

/// What the open dialog permits.
struct OpenFileOptions {
    FileDialogKind kind = FileDialogKind::Files;
    std::vector<std::string> extensions = {};         // the files that the user can choose, such as "png". Empty for all
    bool multiple = false;                            // more than one file
    std::string message = {};                         // a text at the top
    std::string button = {};                          // the label of the main button. Without it, the system picks one
    std::optional<std::filesystem::path> folder = {}; // the one that is visible first. Without it, the last one of the user
};

/// `on_choose` gets at least one path.
void open_file_dialog(OpenFileOptions options,
                      std::function<void(std::vector<std::filesystem::path>)> on_choose);

/// What the save dialog shows first.
struct SaveFileOptions {
    std::string name = {};                    // the name that the user can change, such as "Report.pdf"
    std::vector<std::string> extensions = {}; // the dialog adds the first one to a name without one of them
    std::string message = {};
    std::string button = {};
    std::optional<std::filesystem::path> folder = {};
};

/// The dialog asks before it returns the path of an existing file. It writes nothing.
void save_file_dialog(SaveFileOptions options,
                      std::function<void(std::filesystem::path)> on_choose);

} // namespace composi::ui

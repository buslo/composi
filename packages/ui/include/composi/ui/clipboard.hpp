#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

/// The clipboard that all apps share. A TextField and a TextEditor use it by themselves:
///   MenuItem("Copy the address", [=] { clipboard::set_text(address); });
/// Call these functions on the main thread. Read the clipboard only after an action of the user,
/// because the system can ask the user for permission. A read does not subscribe, so do not use it in a component body.
namespace composi::ui::clipboard {

/// The text, or nothing if the clipboard has none.
std::optional<std::string> text();

/// Replaces everything in the clipboard.
void set_text(std::string const &text);

/// The files and folders, for example after a copy in the Finder. Empty if the clipboard has none.
std::vector<std::filesystem::path> files();

/// Replaces everything in the clipboard. A paste in the Finder then copies the files. Each path must be absolute.
void set_files(std::vector<std::filesystem::path> const &files);

} // namespace composi::ui::clipboard

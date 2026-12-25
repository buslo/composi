#pragma once

#include "win32.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

/// The formats that the clipboard and a drag share. `memory` is a block of CF_UNICODETEXT or CF_HDROP.
namespace composi::ui {

HGLOBAL make_text(std::string const &text);
HGLOBAL make_files(std::vector<std::filesystem::path> const &files);
std::string read_text(HGLOBAL memory);
std::vector<std::filesystem::path> read_files(HGLOBAL memory);

} // namespace composi::ui

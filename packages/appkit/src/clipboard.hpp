#pragma once

#import <AppKit/AppKit.h>

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

/// The functions of clipboard.hpp for one pasteboard. The tests use their own one, so that the clipboard of the user stays.
namespace composi::ui {

std::optional<std::string> read_text(NSPasteboard *board);
void write_text(NSPasteboard *board,
                std::string const &text);
std::vector<std::filesystem::path> read_files(NSPasteboard *board);
void write_files(NSPasteboard *board,
                 std::vector<std::filesystem::path> const &files);

} // namespace composi::ui

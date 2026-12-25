#include "clipboard.hpp"

#include "file_url.hpp"
#include "text.hpp"

#include "composi/ui/clipboard.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace composi::ui {

std::optional<std::string> read_text(NSPasteboard *board) {
    NSString *text = [board stringForType:NSPasteboardTypeString];
    return text != nil ? std::optional<std::string>(text.UTF8String) : std::nullopt;
}

void write_text(NSPasteboard *board,
                std::string const &text) {
    [board clearContents];
    [board setString:native_string(text) forType:NSPasteboardTypeString];
}

std::vector<std::filesystem::path> read_files(NSPasteboard *board) {
    return paths([board readObjectsForClasses:@[ NSURL.class ] options:@{NSPasteboardURLReadingFileURLsOnlyKey : @YES}]);
}

void write_files(NSPasteboard *board,
                 std::vector<std::filesystem::path> const &files) {
    NSMutableArray<NSURL *> *urls = [NSMutableArray array];
    for (std::filesystem::path const &file : files) {
        [urls addObject:file_url(file)];
    }
    [board clearContents];
    [board writeObjects:urls];
}

std::optional<std::string> clipboard::text() {
    return read_text(NSPasteboard.generalPasteboard);
}
void clipboard::set_text(std::string const &text) {
    write_text(NSPasteboard.generalPasteboard, text);
}
std::vector<std::filesystem::path> clipboard::files() {
    return read_files(NSPasteboard.generalPasteboard);
}
void clipboard::set_files(std::vector<std::filesystem::path> const &files) {
    write_files(NSPasteboard.generalPasteboard, files);
}

} // namespace composi::ui

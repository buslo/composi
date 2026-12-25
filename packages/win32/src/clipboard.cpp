#include "clipboard.hpp"

#include "composi/ui/clipboard.hpp"

#include <shellapi.h>
#include <shlobj_core.h>

#include <cstddef>
#include <cstring>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace composi::ui {
namespace {

HGLOBAL make_memory(void const *data,
                    std::size_t size) {
    HGLOBAL const memory = GlobalAlloc(GMEM_MOVEABLE, size);
    winrt::check_pointer(memory);
    std::memcpy(
       GlobalLock(memory),
       data,
       size);
    GlobalUnlock(memory);
    return memory;
}

/// Opens the clipboard. Another program can use it at this moment, and then a second try helps.
class OpenBoard {
public:
    OpenBoard() {
        for (int i = 0; i < 10 && !open_; ++i) {
            if (i > 0) {
                Sleep(10);
            }
            open_ = OpenClipboard(nullptr) != FALSE;
        }
    }
    ~OpenBoard() {
        if (open_) {
            CloseClipboard();
        }
    }
    OpenBoard(OpenBoard const &) = delete;
    OpenBoard &operator=(OpenBoard const &) = delete;

    HGLOBAL read(UINT format) const {
        return open_ ? GetClipboardData(format) : nullptr;
    }
    void write(UINT format,
               HGLOBAL memory) const {
        if (!open_ || EmptyClipboard() == FALSE || SetClipboardData(format, memory) == nullptr) {
            GlobalFree(memory); // or the clipboard owns it
        }
    }

private:
    bool open_ = false;
};

} // namespace

HGLOBAL make_text(std::string const &text) {
    std::wstring lines; // the clipboard has "\r\n" between the lines
    for (wchar_t const letter : wide(text)) {
        if (letter == L'\n' && (lines.empty() || lines.back() != L'\r')) {
            lines += L'\r';
        }
        lines += letter;
    }
    return make_memory(lines.c_str(), (lines.size() + 1) * sizeof(wchar_t));
}

HGLOBAL make_files(std::vector<std::filesystem::path> const &files) {
    DROPFILES const header{
        .pFiles = sizeof(DROPFILES),
        .pt = {},
        .fNC = FALSE,
        .fWide = TRUE,
    };
    std::wstring names;
    for (std::filesystem::path file : files) {
        names += file.make_preferred().wstring() + L'\0';
    }
    names += L'\0';
    std::vector<std::byte> bytes(sizeof header + names.size() * sizeof(wchar_t));
    std::memcpy(
       bytes.data(),
       &header,
       sizeof header);
    std::memcpy(
       bytes.data() + sizeof header,
       names.data(),
       names.size() * sizeof(wchar_t));
    return make_memory(bytes.data(), bytes.size());
}

std::string read_text(HGLOBAL memory) {
    auto const *data = static_cast<wchar_t const *>(GlobalLock(memory));
    if (data == nullptr) {
        return "";
    }
    std::wstring text(data, wcsnlen(data, GlobalSize(memory) / sizeof(wchar_t)));
    GlobalUnlock(memory);
    std::erase(text, L'\r');
    return narrow(text);
}

std::vector<std::filesystem::path> read_files(HGLOBAL memory) {
    auto const drop = static_cast<HDROP>(memory);
    std::vector<std::filesystem::path> files(DragQueryFileW(
       drop,
       0xFFFFFFFF,
       nullptr,
       0));
    for (UINT i = 0; i < files.size(); ++i) {
        std::wstring name(DragQueryFileW(drop, i, nullptr, 0) + 1, L'\0');
        name.resize(DragQueryFileW(
           drop,
           i,
           name.data(),
           static_cast<UINT>(name.size())));
        files[i] = std::move(name);
    }
    return files;
}

std::optional<std::string> clipboard::text() {
    OpenBoard const board;
    HGLOBAL const memory = board.read(CF_UNICODETEXT);
    return memory != nullptr ? std::optional(read_text(memory)) : std::nullopt;
}

void clipboard::set_text(std::string const &text) {
    OpenBoard().write(CF_UNICODETEXT, make_text(text));
}

std::vector<std::filesystem::path> clipboard::files() {
    OpenBoard const board;
    HGLOBAL const memory = board.read(CF_HDROP);
    return memory != nullptr ? read_files(memory) : std::vector<std::filesystem::path>();
}

void clipboard::set_files(std::vector<std::filesystem::path> const &files) {
    OpenBoard().write(CF_HDROP, make_files(files));
}

} // namespace composi::ui

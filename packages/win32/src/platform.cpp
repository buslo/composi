#include "composi/ui/platform/platform.hpp"
#include "composi/ui/settings.hpp"

#include "graphics.hpp"
#include "win32.hpp"

#include <shlobj.h>

#include <array>
#include <filesystem>
#include <string>
#include <utility>

namespace composi::ui {

Color accent_color() {
    static auto const &settings = forever(winrt::Windows::UI::ViewManagement::UISettings());
    WinColor const color = settings.GetColorValue(winrt::Windows::UI::ViewManagement::UIColorType::Accent);
    return {
        color.R / 255.0,
        color.G / 255.0,
        color.B / 255.0,
    };
}

Appearance read_system_appearance() {
    return system_is_dark() ? Appearance::Dark : Appearance::Light;
}

std::string shortcut_label(Shortcut const &shortcut) {
    static std::array<std::pair<std::string, char const *>, 14> const names{{
        {kReturnKey, "Enter"},
        {kEscapeKey, "Esc"},
        {kTabKey, "Tab"},
        {kSpaceKey, "Space"},
        {kBackspaceKey, "Backspace"},
        {kDeleteKey, "Del"},
        {kLeftKey, "Left"},
        {kRightKey, "Right"},
        {kUpKey, "Up"},
        {kDownKey, "Down"},
        {kHomeKey, "Home"},
        {kEndKey, "End"},
        {kPageUpKey, "PgUp"},
        {kPageDownKey, "PgDn"},
    }};
    std::wstring key = wide(shortcut.key);
    CharUpperBuffW(key.data(), static_cast<DWORD>(key.size()));
    std::string label = narrow(key);
    for (auto const &[name, text] : names) {
        if (name == shortcut.key) {
            label = text;
        }
    }
    bool const ctrl = shortcut.command || shortcut.control;
    return std::string(ctrl ? "Ctrl+" : "") + (shortcut.option ? "Alt+" : "") + (shortcut.shift ? "Shift+" : "") + label;
}

std::filesystem::path app_data_folder() {
    PWSTR folder = nullptr;
    winrt::check_hresult(SHGetKnownFolderPath(
       FOLDERID_LocalAppData,
       0,
       nullptr,
       &folder));
    std::filesystem::path path(folder);
    CoTaskMemFree(folder);
    return path;
}

Shortcut back_shortcut() {
    return {
        .key = kLeftKey,
        .command = false,
        .option = true,
    };
}

} // namespace composi::ui

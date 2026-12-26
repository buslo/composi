#include "app_info.hpp"

#include "win32.hpp"

#include <shobjidl_core.h>

#include <filesystem>
#include <string>
#include <system_error>

namespace composi::ui {
namespace {

std::wstring resource_text(wchar_t const *name) {
    HRSRC const found = FindResourceW(
       nullptr,
       name,
       RT_RCDATA);
    HGLOBAL const loaded = found != nullptr ? LoadResource(nullptr, found) : nullptr;
    auto const *text = loaded != nullptr ? static_cast<wchar_t const *>(LockResource(loaded)) : nullptr;
    return text != nullptr ? std::wstring(text) : std::wstring(); // app.rc ends the text with a zero
}

std::wstring program_file() {
    std::wstring path(32768, L'\0'); // the longest path of Windows
    path.resize(GetModuleFileNameW(
       nullptr,
       path.data(),
       static_cast<DWORD>(path.size())));
    return path;
}

/// CMake puts the icon next to the program, with the same name.
std::wstring icon_file() {
    std::filesystem::path icon(program_file());
    icon.replace_extension(L".png");
    std::error_code problem;
    return std::filesystem::exists(icon, problem) ? icon.wstring() : std::wstring();
}

} // namespace

AppInfo const &app_info() {
    static AppInfo const info{
        .id = resource_text(L"COMPOSI_APP_ID"),
        .name = resource_text(L"COMPOSI_APP_NAME"),
        .icon = icon_file(),
        .links = resource_text(L"COMPOSI_APP_LINKS"),
        .files = resource_text(L"COMPOSI_APP_FILES"),
        .program = program_file(),
    };
    return info;
}

void register_app() {
    if (!app_info().id.empty()) {
        SetCurrentProcessExplicitAppUserModelID(app_info().id.c_str());
    }
}

} // namespace composi::ui

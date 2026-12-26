#pragma once

#include <string>

/// What composi_add_app() writes into the program.
namespace composi::ui {

struct AppInfo {
    std::wstring id; // empty without composi_add_app()
    std::wstring name;
    std::wstring icon; // the path of a PNG file, or empty
};

AppInfo const &app_info();

/// Tells Windows the ID, so that the taskbar and the notifications know the app. Call it before the first window.
void register_app();

} // namespace composi::ui

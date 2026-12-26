#pragma once

#include <string>

/// What composi_add_app() writes into the program.
namespace composi::ui {

struct AppInfo {
    std::wstring id; // empty without composi_add_app()
    std::wstring name;
    std::wstring icon;    // the path of a PNG file, or empty
    std::wstring links;   // the schemes of LINKS, with a ";" between them
    std::wstring files;   // the extensions of FILES, in the same form
    std::wstring program; // the path of the .exe
};

AppInfo const &app_info();

/// Tells Windows the ID, so that the taskbar and the notifications know the app. Call it before the first window.
void register_app();

} // namespace composi::ui

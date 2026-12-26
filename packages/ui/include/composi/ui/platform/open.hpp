#pragma once

#include "composi/ui/open.hpp"

#include <filesystem>
#include <string>
#include <vector>

/// The platform calls these functions on the UI thread. The functions of the app run in a later turn of the loop.
namespace composi::ui {

void open_link(std::string text);
void open_files(std::vector<std::filesystem::path> files);

/// Returns false if the app has no OnReopen. The platform then shows the window.
bool reopen();

} // namespace composi::ui

#pragma once

#include "win32.hpp"

#include "composi/ui/file_dialog.hpp"

#include <shobjidl_core.h>

namespace composi::ui {

/// The dialogs of the system, before they are on the screen.
com_ptr<IFileOpenDialog> open_dialog(OpenFileOptions const &options);
com_ptr<IFileSaveDialog> save_dialog(SaveFileOptions const &options);

} // namespace composi::ui

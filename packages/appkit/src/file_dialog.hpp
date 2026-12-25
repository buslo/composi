#pragma once

#include "composi/ui/file_dialog.hpp"

#import <AppKit/AppKit.h>

namespace composi::ui {

/// The native dialogs, before they are on the screen.
NSOpenPanel *open_panel(OpenFileOptions const &options);
NSSavePanel *save_panel(SaveFileOptions const &options);

} // namespace composi::ui

#pragma once

#include "compose/ui/file_dialog.hpp"

#import <AppKit/AppKit.h>

namespace compose::ui {

/// The native dialogs, before they are on the screen.
NSOpenPanel *open_panel(OpenFileOptions const &options);
NSSavePanel *save_panel(SaveFileOptions const &options);

} // namespace compose::ui

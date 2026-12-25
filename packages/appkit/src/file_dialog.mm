#include "file_dialog.hpp"

#include "file_url.hpp"
#include "popup.hpp"
#include "text.hpp"

#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#include <filesystem>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace composi::ui {
namespace {

/// Sets what both dialogs have. An NSOpenPanel is an NSSavePanel.
void configure(NSSavePanel *panel,
               auto const &options) {
    NSMutableArray<UTType *> *types = [NSMutableArray array];
    for (std::string const &extension : options.extensions) {
        if (UTType *type = [UTType typeWithFilenameExtension:native_string(extension)]) {
            [types addObject:type];
        }
    }
    panel.allowedContentTypes = types;
    if (!options.message.empty()) {
        panel.message = native_string(options.message);
    }
    if (!options.button.empty()) {
        panel.prompt = native_string(options.button);
    }
    if (options.folder) {
        panel.directoryURL = file_url(*options.folder);
    }
}

void show(NSSavePanel *panel,
          std::function<void()> on_choose) {
    auto const done = ^(NSModalResponse response) {
        if (response == NSModalResponseOK) {
            on_choose();
        }
    };
    if (NSWindow *window = owner_of(NSApp.keyWindow)) { // the menu with the action closes
        [panel beginSheetModalForWindow:window completionHandler:done];
    } else {
        [panel beginWithCompletionHandler:done];
    }
}

} // namespace

NSOpenPanel *open_panel(OpenFileOptions const &options) {
    NSOpenPanel *panel = [NSOpenPanel openPanel];
    configure(panel, options);
    panel.canChooseFiles = options.kind == FileDialogKind::Files;
    panel.canChooseDirectories = options.kind == FileDialogKind::Folders;
    panel.canCreateDirectories = options.kind == FileDialogKind::Folders;
    panel.allowsMultipleSelection = options.multiple;
    return panel;
}

NSSavePanel *save_panel(SaveFileOptions const &options) {
    NSSavePanel *panel = [NSSavePanel savePanel];
    configure(panel, options);
    panel.canCreateDirectories = YES;
    panel.nameFieldStringValue = native_string(options.name);
    return panel;
}

void open_file_dialog(OpenFileOptions options,
                      std::function<void(std::vector<std::filesystem::path>)> on_choose) {
    NSOpenPanel *panel = open_panel(options);
    show(panel, [=] {
        if (auto const files = paths(panel.URLs); !files.empty()) {
            on_choose(files);
        }
    });
}

void save_file_dialog(SaveFileOptions options,
                      std::function<void(std::filesystem::path)> on_choose) {
    NSSavePanel *panel = save_panel(options);
    show(panel, [=] {
        on_choose(panel.URL.path.UTF8String);
    });
}

} // namespace composi::ui

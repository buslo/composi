// The file dialogs. No test shows one.
#include "../src/file_dialog.hpp"

#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#include <gtest/gtest.h>

namespace composi::ui {

TEST(FileDialog, TheOpenDialogGetsTheOptions) {
    [NSApplication sharedApplication];
    NSOpenPanel *files = open_panel({
        .extensions = {"png", "txt"},
        .multiple = true,
        .message = "Pick",
        .button = "Attach",
        .folder = "/usr/bin",
    });
    EXPECT_TRUE(files.canChooseFiles);
    EXPECT_FALSE(files.canChooseDirectories);
    EXPECT_TRUE(files.allowsMultipleSelection);
    EXPECT_TRUE([files.allowedContentTypes isEqualToArray:(@[ UTTypePNG, UTTypePlainText ])]);
    EXPECT_STREQ(files.message.UTF8String, "Pick");
    EXPECT_STREQ(files.prompt.UTF8String, "Attach");
    EXPECT_STREQ(files.directoryURL.path.UTF8String, "/usr/bin");

    NSOpenPanel *folders = open_panel({.kind = FileDialogKind::Folders});
    EXPECT_FALSE(folders.canChooseFiles);
    EXPECT_TRUE(folders.canChooseDirectories);
    EXPECT_FALSE(folders.allowsMultipleSelection);
}

TEST(FileDialog, TheSaveDialogGetsTheOptions) {
    [NSApplication sharedApplication];
    NSSavePanel *panel = save_panel({
        .name = "Report.pdf",
        .extensions = {"pdf"},
    });
    EXPECT_TRUE([panel.nameFieldStringValue hasPrefix:@"Report"]); // the system can hide the extension
    EXPECT_TRUE([panel.allowedContentTypes isEqualToArray:@[ UTTypePDF ]]);
}

} // namespace composi::ui

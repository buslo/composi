// The clipboard. No test writes to the one of the user.
#include "../src/clipboard.hpp"

#include "composi/ui/widgets.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <optional>
#include <vector>

namespace composi::ui {
namespace {

struct Clipboard : testing::Test {
    NSPasteboard *board = [NSPasteboard pasteboardWithUniqueName];
    ~Clipboard() override {
        [board releaseGlobally];
    }
};

} // namespace

TEST_F(Clipboard, KeepsATextOrFiles) {
    EXPECT_EQ(read_text(board), std::nullopt);
    write_text(board, "Größe 👋");
    EXPECT_EQ(read_text(board), "Größe 👋");
    EXPECT_TRUE(read_files(board).empty());

    std::vector<std::filesystem::path> const files{"/usr/bin", "/tmp/a b – ü.txt"};
    write_files(board, files);
    EXPECT_EQ(read_files(board), files);
}

TEST_F(Clipboard, AWebAddressIsNotAFile) {
    [board clearContents];
    [board writeObjects:@[ [NSURL URLWithString:@"https://example.com/a.png"] ]];
    EXPECT_TRUE(read_files(board).empty());
}

} // namespace composi::ui

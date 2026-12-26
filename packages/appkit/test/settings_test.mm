// The settings that an app keeps in a file. Each test has its own file in a temporary folder.
#include "composi/ui/settings.hpp"

#include "composi/ui/style.hpp"

#include "composi/reactive/drain.hpp"
#include "composi/reactive/state.hpp"

#import <Foundation/Foundation.h>
#include <gtest/gtest.h>

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>

namespace composi::ui {
namespace {

namespace fs = std::filesystem;

class Settings : public testing::Test {
protected:
    fs::path const folder = fs::path(NSTemporaryDirectory().UTF8String) / ("composi-" + std::string(NSUUID.UUID.UUIDString.UTF8String));
    fs::path const file = folder / "app" / "settings.json";

    ~Settings() override {
        std::error_code error;
        fs::remove_all(folder, error);
    }

    static std::string read(fs::path const &path) {
        std::ifstream stream(path);
        return {std::istreambuf_iterator<char>(stream), {}};
    }
    void write(std::string const &text) const {
        fs::create_directories(file.parent_path());
        std::ofstream(file) << text;
    }
    /// The settings as the next start of the app reads them. A store of the same path does not read its file again.
    SettingsStore next_start() const {
        fs::path const copy = folder / ("copy-" + std::string(NSUUID.UUID.UUIDString.UTF8String));
        fs::copy_file(file, copy);
        return SettingsStore::at(copy);
    }
};

} // namespace

TEST_F(Settings, KeepsEachType) {
    SettingsStore const store = SettingsStore::at(file);
    std::string const text = "a \"b\" \\ \n – ü 😀";
    store.state("flag", false) = true;
    store.state("whole", 1) = -7;
    store.state("size", std::size_t{1}) = static_cast<std::size_t>(-1);
    store.state("number", 1.0) = 210.0;
    store.state("fraction", 1.0) = 0.1;
    store.state("text", "x") = text;
    store.state("mode", Appearance::Light) = Appearance::Dark;
    store.state("theme", std::optional<Appearance>{}) = Appearance::Dark;
    store.state("none", std::optional(3)) = std::nullopt;
    store.save();

    SettingsStore const next = next_start();
    EXPECT_EQ(*next.state("flag", false), true);
    EXPECT_EQ(*next.state("whole", 1), -7);
    EXPECT_EQ(*next.state("size", std::size_t{1}), static_cast<std::size_t>(-1));
    EXPECT_EQ(*next.state("number", 1.0), 210.0);
    EXPECT_EQ(*next.state("fraction", 1.0), 0.1);
    EXPECT_EQ(*next.state("text", "x"), text);
    EXPECT_EQ(*next.state("mode", Appearance::Light), Appearance::Dark);
    EXPECT_EQ(*next.state("theme", std::optional<Appearance>{}), Appearance::Dark);
    EXPECT_EQ(*next.state("none", std::optional(3)), std::nullopt);
}

TEST_F(Settings, WritesShortlyAfterAChange) {
    State<double> const width = SettingsStore::at(file).state("width", 210.0);
    width = 300;
    drain();
    EXPECT_FALSE(fs::exists(file));
    [NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:1.5]];
    EXPECT_EQ(read(file), "{\n  \"width\": 300\n}\n");
}

TEST_F(Settings, DoesNotWriteAnInitialValue) {
    SettingsStore const store = SettingsStore::at(file);
    store.state("width", 210.0);
    store.save();
    EXPECT_FALSE(fs::exists(file));
}

TEST_F(Settings, KeepsAKeyThatTheAppDoesNotKnow) {
    write(R"({"newer": "\u00fc \ud83d\ude00", "width": 1.5e2})");
    SettingsStore const store = SettingsStore::at(file);
    State<double> const width = store.state("width", 210.0);
    EXPECT_EQ(*width, 150);
    width = 160;
    store.save();
    EXPECT_EQ(read(file), "{\n  \"newer\": \"ü 😀\",\n  \"width\": 160\n}\n");
}

TEST_F(Settings, KeepsAnUnreadableFileUnderAnotherName) {
    int count = 0;
    for (std::string const text : {"{\"width\": 3", "", "{\"a\": [1]}", "{\"a\": 1} x", "{\"a\": 1,}"}) {
        fs::remove_all(folder);
        write(text);
        fs::path const path = file.parent_path() / std::to_string(++count);
        fs::rename(file, path);
        SettingsStore const store = SettingsStore::at(path);
        State<double> const width = store.state("width", 210.0);
        EXPECT_EQ(*width, 210);
        width = 300;
        store.save();
        EXPECT_EQ(read(path.string() + ".unreadable-1"), text);
        EXPECT_EQ(read(path), "{\n  \"width\": 300\n}\n");
    }
}

TEST_F(Settings, IgnoresAValueOfAnotherType) {
    write(R"({"width": "wide", "count": 1.5, "small": 300})");
    SettingsStore const store = SettingsStore::at(file);
    EXPECT_EQ(*store.state("width", 210.0), 210);
    EXPECT_EQ(*store.state("count", 4), 4);
    EXPECT_EQ(*store.state("small", static_cast<signed char>(4)), 4);
}

TEST_F(Settings, OneKeyIsOneState) {
    State<int> const first = SettingsStore::at(file).state("count", 1);
    first = 2;
    EXPECT_EQ(*SettingsStore::at(file).state("count", 1), 2);
    EXPECT_THROW(SettingsStore::at(file).state("count", 1.0), std::logic_error);
}

} // namespace composi::ui

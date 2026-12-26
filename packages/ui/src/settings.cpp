#include "composi/ui/settings.hpp"

#include "composi/ui/platform/platform.hpp"
#include "settings_json.hpp"

#include "composi/reactive/scope.hpp"

#include <any>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <system_error>
#include <utility>

namespace composi::ui {
namespace {

using detail::SettingsFile;
namespace fs = std::filesystem;

constexpr double kSaveSeconds = 1;

/// No destructor ends the files, because a State can change until the end of the process.
std::map<fs::path, std::unique_ptr<SettingsFile>> &files() {
    static auto &all = *new std::map<fs::path, std::unique_ptr<SettingsFile>>;
    return all;
}

/// `path` with an end that no other file has: settings.json.unreadable-1.
fs::path free_name(fs::path const &path) {
    for (int i = 1;; ++i) {
        fs::path name = path;
        name += ".unreadable-" + std::to_string(i);
        std::error_code error;
        if (!fs::exists(name, error)) {
            return name;
        }
    }
}

/// Writes a new file and gives it the name of the old one, so that a crash does not leave a half of the text.
bool write_file(fs::path const &path,
                std::string const &text) {
    std::error_code error;
    fs::create_directories(path.parent_path(), error);
    fs::path next = path;
    next += ".new";
    std::ofstream stream(next, std::ios::binary);
    stream << text;
    stream.close();
    if (!stream) {
        return false;
    }
    fs::rename(
       next,
       path,
       error);
    return !error;
}

} // namespace

SettingsFile::SettingsFile(fs::path path)
    : path_(std::move(path)) {
    std::error_code error;
    if (fs::status(path_, error).type() == fs::file_type::not_found) {
        return;
    }
    std::ifstream stream(path_, std::ios::binary);
    std::string const text{std::istreambuf_iterator<char>(stream), {}};
    std::optional<SettingValues> values = stream ? read_settings(text) : std::nullopt;
    if (values) {
        values_ = std::move(*values);
        return;
    }
    stream.close();
    fs::rename(
       path_,
       free_name(path_),
       error);
    is_locked_ = static_cast<bool>(error);
    std::fputs(
       "composi: the settings file is not readable. The app starts with the initial values, and keeps the old file.\n",
       stderr);
}

SettingsFile &SettingsFile::open(fs::path const &path) {
    auto &file = files()[path];
    if (!file) {
        file = std::make_unique<SettingsFile>(path);
    }
    return *file;
}

void SettingsFile::add(std::string const &key,
                       std::any state,
                       std::function<SettingValue()> read) {
    Entry &entry = entries_[key];
    entry.state = std::move(state);
    entry.saved = read();
    entry.read = std::move(read);
    entry.watch = std::make_unique<Scope>([this, &entry] { // a map does not move its entries
        if (entry.read() != entry.saved) {
            save_later();
        }
    });
    entry.watch->run();
}

void SettingsFile::save_later() {
    if (std::exchange(waits_, true)) {
        return;
    }
    run_after(kSaveSeconds, [this] {
        waits_ = false;
        save();
    });
}

void SettingsFile::save() {
    for (auto &[key, entry] : entries_) {
        SettingValue now = entry.read();
        if (now != entry.saved) {
            values_[key] = now;
            entry.saved = std::move(now);
            must_write_ = true;
        }
    }
    if (!must_write_ || is_locked_) {
        return;
    }
    must_write_ = !write_file(path_, write_settings(values_));
    if (must_write_) {
        std::fputs("composi: cannot write the settings file\n", stderr);
    }
}

void save_all_settings() {
    for (auto const &[path, file] : files()) {
        file->save();
    }
}

SettingsStore::SettingsStore(std::string const &name)
    : SettingsStore(at(app_data_folder() / fs::path(std::u8string(name.begin(), name.end())) / "settings.json")) {}

SettingsStore SettingsStore::at(fs::path const &file) {
    return SettingsStore(SettingsFile::open(file));
}

} // namespace composi::ui

#include "composi/query/query_files.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <mutex>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace composi::detail {
namespace {

namespace fs = std::filesystem;

constexpr char const *kEnd = ".query";
constexpr char const *kNewEnd = ".new"; // of a file that is not complete

/// FNV-1a. It gives the same number in each run and on each system, and std::hash does not promise that.
std::uint64_t hash_of(std::string const &text) {
    std::uint64_t hash = 0xcbf29ce484222325;
    for (char const c : text) {
        hash = (hash ^ static_cast<unsigned char>(c)) * 0x100000001b3;
    }
    return hash;
}

/// A file starts with its id, because two ids can have the same hash.
std::string head_of(std::string const &id) {
    return std::to_string(id.size()) + "\n" + id;
}

struct File {
    fs::path path;
    std::uintmax_t size;
    fs::file_time_type time;
};

/// Only our own files, because the app can give us a folder with others.
std::vector<File> files_in(fs::path const &folder) {
    std::vector<File> found;
    std::error_code error;
    for (fs::directory_iterator one(
            folder,
            error);
         !error && one != fs::directory_iterator(); one.increment(error)) {
        fs::path const &path = one->path();
        if (path.extension() == kEnd || (path.extension() == kNewEnd && path.stem().extension() == kEnd)) {
            std::error_code gone; // another client can remove it now
            std::uintmax_t const size = one->file_size(gone);
            fs::file_time_type const time = one->last_write_time(gone);
            if (!gone) {
                found.push_back({
                    path,
                    size,
                    time,
                });
            }
        }
    }
    return found;
}

} // namespace

QueryFiles::QueryFiles(QueryClientOptions options)
    : options_(std::move(options)) {}

fs::path QueryFiles::path_of(std::string const &id) const {
    std::array<char, 17> name{};
    std::snprintf(
       name.data(),
       name.size(),
       "%016llx",
       static_cast<unsigned long long>(hash_of(id)));
    return options_.folder / (std::string(name.data()) + kEnd);
}

std::optional<std::string> QueryFiles::read(std::string const &id) {
    std::lock_guard const lock(mutex_);
    std::ifstream stream(path_of(id), std::ios::binary);
    if (!stream) {
        return std::nullopt;
    }
    std::string text{std::istreambuf_iterator<char>(stream), {}};
    std::string const head = head_of(id);
    if (!text.starts_with(head)) {
        return std::nullopt;
    }
    return text.substr(head.size());
}

void QueryFiles::write(std::string const &id,
                       std::string const &text) {
    std::lock_guard const lock(mutex_);
    if (closed_) {
        return;
    }
    std::error_code error;
    if (fs::create_directories(options_.folder, error)) {
        fs::permissions(
           options_.folder,
           fs::perms::owner_all,
           error); // the other users of the computer cannot read it
    }
    // A new file that gets the name of the old one, so that a crash does not leave a half of the text.
    fs::path const path = path_of(id);
    fs::path next = path;
    next += kNewEnd;
    std::ofstream stream(next, std::ios::binary);
    stream << head_of(id) << text;
    stream.close();
    if (stream) {
        fs::rename(
           next,
           path,
           error);
    }
    if (!stream || error) {
        std::fputs("composi: cannot write a value into the folder of the QueryClient\n", stderr);
    }
}

void QueryFiles::remove(std::string const &id) {
    std::lock_guard const lock(mutex_);
    std::error_code error;
    fs::remove(path_of(id), error);
}

void QueryFiles::remove_oldest() const {
    std::vector<File> files = files_in(options_.folder);
    std::ranges::sort(
       files,
       std::ranges::greater{},
       &File::time);
    std::uintmax_t all = 0;
    for (File const &file : files) {
        all += file.size;
        if (all > options_.max_bytes) {
            std::error_code error;
            fs::remove(file.path, error);
        }
    }
}

void QueryFiles::close() {
    std::lock_guard const lock(mutex_);
    closed_ = true;
    for (File const &file : files_in(options_.folder)) {
        std::error_code error;
        if (!fs::remove(file.path, error) && error) {
            std::fputs("composi: cannot remove a file of the QueryClient\n", stderr);
        }
    }
}

} // namespace composi::detail

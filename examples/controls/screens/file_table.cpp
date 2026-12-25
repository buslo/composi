#include "screens/file_table.hpp"

#include "composi/reactive/state.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace controls {

namespace fs = std::filesystem;

namespace {

struct File {
    fs::path path;
    std::string name;
    std::string kind;
    std::optional<std::uintmax_t> size; // nothing for a folder
};

std::vector<File> files_in(fs::path const &folder) {
    std::vector<File> files;
    std::error_code error;
    for (fs::directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
        std::string const name = it->path().filename().string();
        if (name.starts_with(".")) {
            continue;
        }
        std::error_code skipped; // a file can be gone already
        bool const is_folder = it->is_directory(skipped);
        std::string const ending = it->path().extension().string();
        files.push_back({
            it->path(),
            name,
            is_folder ? "Folder" : ending.empty() ? "File"
                                                  : ending.substr(1),
            is_folder ? std::nullopt : std::optional(it->file_size(skipped)),
        });
    }
    return files;
}

std::string size_text(std::optional<std::uintmax_t> size) {
    if (!size) {
        return "–";
    }
    double value = static_cast<double>(*size);
    for (char const *unit : {"B", "KB", "MB"}) {
        if (value < 1000) {
            return std::format(
               "{:.0f} {}",
               value,
               unit);
        }
        value /= 1000;
    }
    return std::format("{:.1f} GB", value);
}

std::string lower(std::string text) {
    std::ranges::transform(
       text,
       text.begin(),
       [](unsigned char c) {
           return static_cast<char>(std::tolower(c));
       });
    return text;
}

fs::path home() {
    char const *folder = std::getenv("HOME");
    return folder != nullptr ? fs::path(folder) : fs::current_path();
}

Component const files_of([](State<fs::path> folder,
                            fs::path shown) {
    State files{std::make_shared<std::vector<File> const>(files_in(shown))}; // one time for each folder
    State<std::vector<int>> selected{std::vector<int>{}};
    State sort{TableSort{.column = 0}};

    auto const all = *files;
    std::vector<int> ids(all->size());
    for (std::size_t i = 0; i < ids.size(); ++i) {
        ids[i] = static_cast<int>(i);
    }
    auto const file = [=](int id) -> File const & {
        return (*all)[static_cast<std::size_t>(id)];
    };

    Table(
       ids,
       selected,
       {
           {
               .title = "Name",
               .cell = [=](int id) {
                   Text(file(id).name);
               },
               .min = 120,
               .less = [=](int a, int b) {
                   return lower(file(a).name) < lower(file(b).name);
               },
           },
           {
               .title = "Kind",
               .cell = [=](int id) {
                   Text(file(id).kind);
               },
               .width = 80,
               .less = [=](int a, int b) {
                   return file(a).kind < file(b).kind;
               },
           },
           {
               .title = "Size",
               .cell = [=](int id) {
                   Text(size_text(file(id).size));
               },
               .width = 80,
               .align = Align::End,
               .less = [=](int a, int b) {
                   return file(a).size < file(b).size;
               },
           },
       },
       {
           .sort = sort,
           .around_row = [=](int id, Chain row) {
               return std::move(row) | Draggable{Files{{file(id).path}}};
           },
           .on_open = [=](int id) {
               if (!file(id).size) {
                   folder = file(id).path;
               }
           },
       })
       | TableStyle::Striped;
});

} // namespace

Component const file_table([] {
    State folder{home()};
    fs::path const shown = *folder;

    Column([=] {
        Row({.spacing = 8}, [=] {
            Button("Up", [=] {
                folder = shown.parent_path();
            }) | Disabled{!shown.has_relative_path()};
            Text(shown.string()) | MaxLines{1};
            Spacer();
        }) | Padding{12, 10};
        Keyed(
           shown.string(),
           files_of,
           folder,
           shown);
    });
});

} // namespace controls

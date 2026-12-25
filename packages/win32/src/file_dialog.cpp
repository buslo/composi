#include "file_dialog.hpp"

#include "app.hpp"
#include "loop.hpp"
#include "window.hpp"

#include <filesystem>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace composi::ui {
namespace {

std::filesystem::path path_of(IShellItem &item) {
    wchar_t *name = nullptr;
    if (FAILED(item.GetDisplayName(SIGDN_FILESYSPATH, &name))) {
        return {}; // a place that has no path, such as a phone
    }
    std::filesystem::path path(name);
    CoTaskMemFree(name);
    return path;
}

/// Sets what both dialogs have.
void configure(IFileDialog &dialog,
               auto const &options) {
    if (!options.extensions.empty()) {
        std::wstring pattern;
        for (std::string const &extension : options.extensions) {
            pattern += (pattern.empty() ? L"*." : L";*.") + wide(extension);
        }
        COMDLG_FILTERSPEC const filter{pattern.c_str(), pattern.c_str()};
        winrt::check_hresult(dialog.SetFileTypes(1, &filter));
        winrt::check_hresult(dialog.SetDefaultExtension(wide(options.extensions.front()).c_str()));
    }
    if (!options.message.empty()) {
        dialog.SetTitle(wide(options.message).c_str());
    }
    if (!options.button.empty()) {
        dialog.SetOkButtonLabel(wide(options.button).c_str());
    }
    if (options.folder) {
        std::filesystem::path folder = *options.folder;
        com_ptr<IShellItem> item;
        if (SUCCEEDED(SHCreateItemFromParsingName(
               folder.make_preferred().c_str(),
               nullptr,
               winrt::guid_of<IShellItem>(),
               item.put_void()))) {
            dialog.SetFolder(item.get());
        }
    }
}

void add_options(IFileDialog &dialog,
                 FILEOPENDIALOGOPTIONS more) {
    FILEOPENDIALOGOPTIONS options{};
    dialog.GetOptions(&options);
    winrt::check_hresult(dialog.SetOptions(options | FOS_FORCEFILESYSTEM | more));
}

/// The active window of the app, or null.
HWND owner() {
    HWND const active = GetActiveWindow();
    App *app = App::current();
    for (WindowElement *window : app != nullptr ? app->windows() : std::vector<WindowElement *>()) {
        if (window->handle() == active) {
            return active;
        }
    }
    return nullptr;
}

} // namespace

com_ptr<IFileOpenDialog> open_dialog(OpenFileOptions const &options) {
    auto dialog = winrt::create_instance<IFileOpenDialog>(CLSID_FileOpenDialog);
    bool const folders = options.kind == FileDialogKind::Folders;
    add_options(
       *dialog,
       (folders ? FOS_PICKFOLDERS : 0) | (options.multiple ? FOS_ALLOWMULTISELECT : 0));
    if (folders) {
        OpenFileOptions without = options;
        without.extensions.clear();
        configure(*dialog, without);
    } else {
        configure(*dialog, options);
    }
    return dialog;
}

com_ptr<IFileSaveDialog> save_dialog(SaveFileOptions const &options) {
    auto dialog = winrt::create_instance<IFileSaveDialog>(CLSID_FileSaveDialog);
    add_options(*dialog, FOS_OVERWRITEPROMPT);
    configure(*dialog, options);
    dialog->SetFileName(wide(options.name).c_str());
    return dialog;
}

// The dialog has its own loop until the user closes it, so it starts in a later turn, when no element runs an action.

void open_file_dialog(OpenFileOptions options,
                      std::function<void(std::vector<std::filesystem::path>)> on_choose) {
    run_later([options = std::move(options), on_choose = std::move(on_choose)] {
        auto const dialog = open_dialog(options);
        com_ptr<IShellItemArray> items;
        if (FAILED(dialog->Show(owner())) || FAILED(dialog->GetResults(items.put()))) {
            return;
        }
        DWORD count = 0;
        items->GetCount(&count);
        std::vector<std::filesystem::path> files;
        for (DWORD i = 0; i < count; ++i) {
            com_ptr<IShellItem> item;
            if (SUCCEEDED(items->GetItemAt(i, item.put()))) {
                if (auto path = path_of(*item); !path.empty()) {
                    files.push_back(std::move(path));
                }
            }
        }
        if (!files.empty()) {
            on_choose(std::move(files));
        }
    });
}

void save_file_dialog(SaveFileOptions options,
                      std::function<void(std::filesystem::path)> on_choose) {
    run_later([options = std::move(options), on_choose = std::move(on_choose)] {
        auto const dialog = save_dialog(options);
        com_ptr<IShellItem> item;
        if (SUCCEEDED(dialog->Show(owner())) && SUCCEEDED(dialog->GetResult(item.put()))) {
            if (auto path = path_of(*item); !path.empty()) {
                on_choose(std::move(path));
            }
        }
    });
}

} // namespace composi::ui

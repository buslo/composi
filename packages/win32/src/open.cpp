#include "open.hpp"

#include "app_info.hpp"
#include "loop.hpp"
#include "win32.hpp"

#include "composi/ui/platform/open.hpp"
#include "composi/ui/run.hpp"

#include <shellapi.h>
#include <shlobj.h>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace composi::ui {
namespace {

constexpr wchar_t const *kClass = L"composi.open";
constexpr ULONG_PTR kMessage = 0x636d7073; // "cmps", so that we do not read the data of another program
constexpr int kTries = 50;                 // 5 seconds for a process that starts at the same time

/// What the user wants to open: one link, or some files, or nothing.
struct Request {
    std::wstring link = {};
    std::vector<std::wstring> files = {};
};

std::vector<std::wstring> split(std::wstring_view text,
                                wchar_t separator) {
    std::vector<std::wstring> parts;
    while (!text.empty()) {
        std::size_t const end = std::min(text.find(separator), text.size());
        if (end > 0) {
            parts.emplace_back(text.substr(0, end));
        }
        text.remove_prefix(std::min(end + 1, text.size()));
    }
    return parts;
}

bool is_link(std::wstring const &text) {
    return std::ranges::any_of(split(app_info().links, L';'), [&](std::wstring const &scheme) {
        return text.size() > scheme.size() && text[scheme.size()] == L':' && _wcsnicmp(text.c_str(), scheme.c_str(), scheme.size()) == 0;
    });
}

Request read_arguments() {
    int count = 0;
    wchar_t **const all = CommandLineToArgvW(GetCommandLineW(), &count);
    Request request;
    for (int i = 1; all != nullptr && i < count; ++i) {
        if (i == 1 && is_link(all[i])) {
            request.link = all[i];
            break; // a web page can write the link, so it must not add a file
        }
        std::error_code error;
        std::filesystem::path const path = std::filesystem::absolute(all[i], error); // the other process has another folder
        if (!app_info().files.empty() && !error && std::filesystem::is_regular_file(path, error)) {
            request.files.push_back(path.wstring());
        }
    }
    LocalFree(all);
    return request;
}

Request &arguments() {
    static Request request;
    return request;
}

void open(Request const &request) {
    if (!request.link.empty()) {
        open_link(narrow(request.link));
    } else if (!request.files.empty()) {
        open_files({request.files.begin(), request.files.end()});
    }
}

/// One line for the link, and one for each file. A path cannot have a line break.
std::wstring text_of(Request const &request) {
    std::wstring text = request.link;
    for (std::wstring const &file : request.files) {
        text += L"\n" + file;
    }
    return text;
}

Request request_of(std::wstring_view text) {
    std::size_t const end = std::min(text.find(L'\n'), text.size());
    return {
        .link = std::wstring(text.substr(0, end)),
        .files = split(text.substr(end), L'\n'),
    };
}

LRESULT CALLBACK handle_message(HWND window,
                                UINT message,
                                WPARAM wparam,
                                LPARAM lparam) noexcept {
    if (message == WM_COPYDATA) {
        auto const &data = *reinterpret_cast<COPYDATASTRUCT const *>(lparam);
        if (data.dwData != kMessage) {
            return FALSE;
        }
        Request request = request_of({
            static_cast<wchar_t const *>(data.lpData),
            data.cbData / sizeof(wchar_t),
        });
        run_later([=] { // the other process waits for the answer
            if (request.link.empty() && request.files.empty()) {
                if (!reopen()) {
                    bring_to_front();
                }
            } else {
                open(request);
            }
        });
        return TRUE;
    }
    return DefWindowProcW(
       window,
       message,
       wparam,
       lparam);
}

/// Returns false if no process answers.
bool send_to_first(Request const &request) {
    std::wstring const text = text_of(request);
    for (int i = 0; i < kTries; ++i) {
        HWND const window = FindWindowExW(
           HWND_MESSAGE,
           nullptr,
           kClass,
           app_info().id.c_str());
        if (window != nullptr) {
            DWORD process = 0;
            GetWindowThreadProcessId(window, &process);
            AllowSetForegroundWindow(process); // the user started this one, so only this one can permit it
            COPYDATASTRUCT data{
                .dwData = kMessage,
                .cbData = static_cast<DWORD>(text.size() * sizeof(wchar_t)),
                .lpData = const_cast<wchar_t *>(text.data()),
            };
            DWORD_PTR answer = FALSE;
            LRESULT const sent = SendMessageTimeoutW(
               window,
               WM_COPYDATA,
               0,
               reinterpret_cast<LPARAM>(&data),
               SMTO_ABORTIFHUNG,
               5000,
               &answer);
            return sent != 0 && answer != FALSE;
        }
        Sleep(100);
    }
    return false;
}

/// Returns true if the value is new.
bool write(std::wstring const &key,
           wchar_t const *name,
           std::wstring const &value) {
    std::wstring const path = L"Software\\Classes\\" + key;
    std::wstring old(32768, L'\0');
    auto size = static_cast<DWORD>(old.size() * sizeof(wchar_t));
    if (RegGetValueW(
           HKEY_CURRENT_USER,
           path.c_str(),
           name,
           RRF_RT_REG_SZ,
           nullptr,
           old.data(),
           &size)
        == ERROR_SUCCESS
        && value
        == old.c_str()) {
        return false;
    }
    RegSetKeyValueW(
       HKEY_CURRENT_USER,
       path.c_str(),
       name,
       REG_SZ,
       value.c_str(),
       static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t)));
    return true;
}

/// Also after the user moved the program, because the registry has its path.
void write_registry() {
    AppInfo const &info = app_info();
    std::wstring const command = L"\"" + info.program + L"\" \"%1\"";
    bool is_new = false;
    for (std::wstring const &scheme : split(info.links, L';')) {
        is_new |= write(
           scheme,
           nullptr,
           L"URL:" + info.name);
        is_new |= write(
           scheme,
           L"URL Protocol",
           L"");
        is_new |= write(
           scheme + L"\\shell\\open\\command",
           nullptr,
           command);
    }
    for (std::wstring const &extension : split(info.files, L';')) {
        std::wstring const type = info.id + L"." + extension;
        is_new |= write(
           type,
           nullptr,
           info.name);
        is_new |= write(
           type + L"\\DefaultIcon",
           nullptr,
           L"\"" + info.program + L"\",0");
        is_new |= write(
           type + L"\\shell\\open\\command",
           nullptr,
           command);
        is_new |= write(
           L"." + extension + L"\\OpenWithProgids",
           type.c_str(),
           L""); // the user decides which app is the default
    }
    if (is_new) {
        SHChangeNotify(
           SHCNE_ASSOCCHANGED,
           SHCNF_IDLIST,
           nullptr,
           nullptr);
    }
}

} // namespace

bool start_opening() {
    AppInfo const &info = app_info();
    if (info.id.empty() || (info.links.empty() && info.files.empty())) {
        return true;
    }
    arguments() = read_arguments();
    CreateMutexW( // it stays until the process ends
       nullptr,
       FALSE,
       (L"Local\\composi." + info.id).c_str());
    if (GetLastError() == ERROR_ALREADY_EXISTS && send_to_first(arguments())) {
        return false;
    }
    start_loop_messages(); // before the window below, because its messages need it
    WNDCLASSW type{};
    type.lpfnWndProc = handle_message;
    type.hInstance = GetModuleHandleW(nullptr);
    type.lpszClassName = kClass;
    RegisterClassW(&type);
    winrt::check_pointer(CreateWindowExW(
       0,
       kClass,
       info.id.c_str(),
       0,
       0,
       0,
       0,
       0,
       HWND_MESSAGE,
       nullptr,
       type.hInstance,
       nullptr));
    write_registry();
    return true;
}

void open_arguments() {
    open(arguments());
}

} // namespace composi::ui

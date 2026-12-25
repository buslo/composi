#include "loop.hpp"

#include "win32.hpp"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <memory>
#include <unordered_map>
#include <utility>

namespace composi::ui {
namespace {

using Task = std::function<void()>;

constexpr UINT kRun = WM_APP + 1;
HWND g_window = nullptr;

std::unordered_map<UINT_PTR, Task> &timers() {
    static std::unordered_map<UINT_PTR, Task> all;
    return all;
}

/// An error of the app ends the process here, because Windows cannot carry an exception through a window procedure.
LRESULT CALLBACK handle(HWND window,
                        UINT message,
                        WPARAM wparam,
                        LPARAM lparam) noexcept {
    if (message == kRun) {
        std::unique_ptr<Task> const task(reinterpret_cast<Task *>(lparam));
        (*task)();
        return 0;
    }
    if (message == WM_TIMER) {
        KillTimer(window, wparam);
        if (auto node = timers().extract(wparam); !node.empty()) {
            node.mapped()();
        }
        return 0;
    }
    return DefWindowProcW(
       window,
       message,
       wparam,
       lparam);
}

} // namespace

void start_loop_messages() {
    if (g_window != nullptr) {
        return;
    }
    WNDCLASSW type{};
    type.lpfnWndProc = handle;
    type.hInstance = GetModuleHandleW(nullptr);
    type.lpszClassName = L"ComposiLoop";
    RegisterClassW(&type);
    g_window = CreateWindowExW(
       0,
       type.lpszClassName,
       L"",
       0,
       0,
       0,
       0,
       0,
       HWND_MESSAGE,
       nullptr,
       type.hInstance,
       nullptr);
    winrt::check_pointer(g_window);
}

void run_later(Task task) {
    auto owned = std::make_unique<Task>(std::move(task));
    if (PostMessageW(g_window, kRun, 0, reinterpret_cast<LPARAM>(owned.get())) != 0) {
        owned.release(); // handle() deletes it
    }
}

void run_after(double seconds,
               Task task) {
    static UINT_PTR count = 0;
    timers().emplace(++count, std::move(task));
    SetTimer(
       g_window,
       count,
       static_cast<UINT>(std::max(0.0, seconds) * 1000),
       nullptr);
}

} // namespace composi::ui

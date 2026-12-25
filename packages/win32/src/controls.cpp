// Link. The other controls are the same on each platform, and `ui` draws them.
#include "composi/ui/controls.hpp"

#include "win32.hpp"

#include "composi/ui/widgets.hpp"

#include <shellapi.h>

#include <string>
#include <utility>

namespace composi::ui {

Chain Link(std::string label,
           std::string url) {
    constexpr Color kLink{0.2, 0.5, 0.95};
    auto const open = [=] {
        // The shell can start any program, so only an address with a scheme goes there.
        std::wstring const address = wide(url);
        bool const is_url = url.find(':') != std::string::npos && url.find(':') > 1 && url.find_first_of("\\ ") == std::string::npos;
        if (!is_url || reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", address.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) <= 32) {
            OutputDebugStringW((L"composi: cannot open the URL: " + address + L"\n").c_str());
        }
    };
    return Text(std::move(label))
           | Foreground{kLink}
           | OnClick{open}
           | Accessibility{.role = Role::Link}
           | Cursor{CursorShape::Hand};
}

} // namespace composi::ui

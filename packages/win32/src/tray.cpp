#include "tray.hpp"

#include "image.hpp"

#include "composi/layout/node.hpp"

#include <shellapi.h>

#include <algorithm>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace composi::ui {
namespace {

constexpr UINT kIconMessage = WM_APP + 1;
constexpr UINT kIconId = 1; // each icon has its own window

/// The taskbar sends it to each window after a restart, and then it has no icons.
UINT taskbar_created() {
    static UINT const message = RegisterWindowMessageW(L"TaskbarCreated");
    return message;
}

/// The taskbar has its own light or dark mode, and not the one of the apps.
bool taskbar_is_dark() {
    DWORD is_light = 0;
    DWORD size = sizeof is_light;
    RegGetValueW(
       HKEY_CURRENT_USER,
       L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
       L"SystemUsesLightTheme",
       RRF_RT_REG_DWORD,
       nullptr,
       &is_light,
       &size);
    return is_light == 0;
}

std::optional<RECT> icon_frame(HWND window) {
    NOTIFYICONIDENTIFIER id{};
    id.cbSize = sizeof id;
    id.hWnd = window;
    id.uID = kIconId;
    RECT frame{};
    return SUCCEEDED(Shell_NotifyIconGetRect(&id, &frame)) ? std::optional(frame) : std::nullopt;
}

struct TrayIconNode : layout::LayoutNode {
    std::shared_ptr<TrayAnchor> anchor;
    SystemTrayOptions options;
    std::function<void(bool)> click;
    TrayIconNode(std::shared_ptr<TrayAnchor> a,
                 SystemTrayOptions o,
                 std::function<void(bool)> c)
        : anchor(std::move(a)),
          options(std::move(o)),
          click(std::move(c)) {}
    std::unique_ptr<layout::Element> make_element() const override {
        return std::make_unique<TrayIconElement>(anchor);
    }
    void update(layout::Element &element) const override {
        static_cast<TrayIconElement &>(element).set(options, click);
    }
};

} // namespace

/// Windows itself shows which icon the pointer is on, so `is_open` changes nothing.
Chain tray_icon(std::shared_ptr<TrayAnchor> anchor,
                SystemTrayOptions options,
                std::function<void(bool)> click,
                bool) {
    return Chain{std::make_shared<TrayIconNode>(
       std::move(anchor),
       std::move(options),
       std::move(click))};
}

TrayIconElement::TrayIconElement(std::shared_ptr<TrayAnchor> const &anchor)
    : anchor_(anchor) {
    static wchar_t const *const name = [] {
        WNDCLASSEXW type{};
        type.cbSize = sizeof type;
        type.lpfnWndProc = handle_message;
        type.hInstance = GetModuleHandleW(nullptr);
        type.lpszClassName = L"composi.tray";
        winrt::check_bool(RegisterClassExW(&type));
        return type.lpszClassName;
    }();
    // Not a message-only window, because that one does not get the message about a new taskbar.
    handle_ = CreateWindowExW(
       WS_EX_TOOLWINDOW,
       name,
       L"",
       WS_POPUP,
       0,
       0,
       0,
       0,
       nullptr,
       nullptr,
       GetModuleHandleW(nullptr),
       nullptr);
    winrt::check_pointer(handle_);
    SetWindowLongPtrW(
       handle_,
       GWLP_USERDATA,
       reinterpret_cast<LONG_PTR>(this));
    show(NIM_ADD);
    anchor_->frame = [window = handle_]() -> std::optional<layout::Rect> {
        auto const frame = icon_frame(window);
        if (!frame) {
            return std::nullopt;
        }
        return layout::Rect{
            {static_cast<double>(frame->left), static_cast<double>(frame->top)},
            {
                static_cast<double>(frame->right - frame->left),
                static_cast<double>(frame->bottom - frame->top),
            },
        };
    };
    anchor_->is_pressed = [window = handle_] {
        POINT at{};
        GetCursorPos(&at);
        auto const frame = icon_frame(window);
        bool const is_down = GetAsyncKeyState(VK_LBUTTON) < 0 || GetAsyncKeyState(VK_RBUTTON) < 0;
        return is_down && frame && PtInRect(&*frame, at) != FALSE;
    };
}

TrayIconElement::~TrayIconElement() {
    *anchor_ = {};
    show(NIM_DELETE);
    SetWindowLongPtrW(
       handle_,
       GWLP_USERDATA,
       0);
    DestroyWindow(handle_);
    if (icon_ != nullptr) {
        DestroyIcon(icon_);
    }
}

void TrayIconElement::set(SystemTrayOptions const &options,
                          std::function<void(bool)> click) {
    click_ = std::move(click);
    if (options.icon == file_ && options.tooltip == tooltip_) {
        return;
    }
    tooltip_ = options.tooltip;
    if (options.icon != file_) {
        file_ = options.icon;
        load_icon();
    }
    show(NIM_MODIFY);
}

void TrayIconElement::load_icon() {
    HICON const old = icon_;
    icon_ = nullptr;
    if (!file_.empty()) {
        ImageElement image;
        image.set(
           file_,
           Fit::Contain,
           taskbar_is_dark() ? Color{1, 1, 1} : Color{0, 0, 0});
        icon_ = image.make_icon(GetSystemMetricsForDpi(SM_CXSMICON, GetDpiForWindow(handle_)));
    }
    if (old != nullptr) {
        show(NIM_MODIFY); // the taskbar must not use the old one anymore
        DestroyIcon(old);
    }
}

void TrayIconElement::show(DWORD command) const {
    NOTIFYICONDATAW data{};
    data.cbSize = sizeof data;
    data.hWnd = handle_;
    data.uID = kIconId;
    data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    data.uCallbackMessage = kIconMessage;
    data.hIcon = icon_;
    std::wstring const text = wide(tooltip_);
    std::copy_n(
       text.begin(),
       std::min(text.size(), std::size(data.szTip) - 1),
       data.szTip);
    Shell_NotifyIconW(command, &data);
    if (command == NIM_ADD) {
        data.uVersion = NOTIFYICON_VERSION_4; // or the messages have another form
        Shell_NotifyIconW(NIM_SETVERSION, &data);
    }
}

void TrayIconElement::clicked(bool is_secondary) const {
    std::function<void(bool)> const click = click_; // a copy, because the function can replace the original
    if (click) {
        click(is_secondary);
    }
}

LRESULT CALLBACK TrayIconElement::handle_message(HWND window,
                                                 UINT message,
                                                 WPARAM wparam,
                                                 LPARAM lparam) noexcept {
    auto *element = reinterpret_cast<TrayIconElement *>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (element == nullptr) {
        return DefWindowProcW(
           window,
           message,
           wparam,
           lparam);
    }
    if (message == taskbar_created()) {
        element->show(NIM_ADD);
        return 0;
    }
    switch (message) {
    case kIconMessage:
        switch (LOWORD(lparam)) {
        case NIN_SELECT:
        case NIN_KEYSELECT:
            element->clicked(false);
            break;
        case WM_CONTEXTMENU:
            element->clicked(true);
            break;
        default:
            break;
        }
        return 0;
    case WM_SETTINGCHANGE: // the taskbar can be light or dark now
    case WM_DPICHANGED:
        element->load_icon();
        element->show(NIM_MODIFY);
        return 0;
    default:
        return DefWindowProcW(
           window,
           message,
           wparam,
           lparam);
    }
}

} // namespace composi::ui

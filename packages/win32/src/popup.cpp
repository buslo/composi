#include "popup.hpp"

#include "graphics.hpp"
#include "window.hpp"

#include <dwmapi.h>
#include <windows.ui.composition.interop.h>

#include <string_view>

namespace composi::ui {
namespace {

constexpr wchar_t const *kClass = L"composi.popup";

} // namespace

PopupWindow::PopupWindow(WindowElement &owner,
                         wuc::Visual const &content)
    : owner_(owner.handle()) {
    static bool const is_registered = [] {
        WNDCLASSEXW type{};
        type.cbSize = sizeof type;
        type.lpfnWndProc = handle_message;
        type.hInstance = GetModuleHandleW(nullptr);
        type.lpszClassName = kClass;
        return RegisterClassExW(&type) != 0;
    }();
    winrt::check_bool(is_registered);
    handle_ = CreateWindowExW(
       WS_EX_NOREDIRECTIONBITMAP | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
       kClass,
       L"",
       WS_POPUP,
       0,
       0,
       1,
       1,
       owner_,
       nullptr,
       GetModuleHandleW(nullptr),
       nullptr);
    winrt::check_pointer(handle_);
    SetWindowLongPtrW(
       handle_,
       GWLP_USERDATA,
       reinterpret_cast<LONG_PTR>(&owner));
    BOOL const on = TRUE;
    DwmSetWindowAttribute(
       handle_,
       DWMWA_USE_HOSTBACKDROPBRUSH,
       &on,
       sizeof on); // the blur of a material. It needs Windows 11

    wuc::Compositor const &compositor = Graphics::get().compositor();
    root_ = compositor.CreateContainerVisual();
    root_.Children().InsertAtTop(content);
    auto const interop = compositor.as<ABI::Windows::UI::Composition::Desktop::ICompositorDesktopInterop>();
    winrt::check_hresult(interop->CreateDesktopWindowTarget(
       handle_,
       FALSE,
       reinterpret_cast<ABI::Windows::UI::Composition::Desktop::IDesktopWindowTarget **>(winrt::put_abi(target_))));
    target_.Root(root_);
    RegisterDragDrop(handle_, owner.drop_target());
}

PopupWindow::~PopupWindow() {
    disconnect();
    root_.Children().RemoveAll();
    target_.Root(nullptr);
    DestroyWindow(handle_);
}

void PopupWindow::disconnect() {
    RevokeDragDrop(handle_);
    SetWindowLongPtrW(
       handle_,
       GWLP_USERDATA,
       0);
}

void PopupWindow::place(RECT frame,
                        bool is_hidden) {
    root_.Offset({
        static_cast<float>(-frame.left),
        static_cast<float>(-frame.top),
        0,
    });
    POINT origin{0, 0};
    ClientToScreen(owner_, &origin);
    OffsetRect(
       &frame,
       origin.x,
       origin.y);
    bool const was_visible = IsWindowVisible(handle_) != FALSE;
    bool const is_visible = !is_hidden && IsWindowVisible(owner_) != FALSE;
    UINT const change = is_visible == was_visible ? SWP_NOZORDER : is_visible ? SWP_SHOWWINDOW
                                                                              : SWP_HIDEWINDOW;
    SetWindowPos(
       handle_,
       HWND_TOP,
       frame.left,
       frame.top,
       frame.right - frame.left,
       frame.bottom - frame.top,
       SWP_NOACTIVATE | SWP_NOOWNERZORDER | change);
}

bool PopupWindow::is_at_pointer(HWND owner) {
    POINT at{};
    GetCursorPos(&at);
    HWND const window = WindowFromPoint(at);
    wchar_t name[32] = {};
    return window != nullptr && GetWindow(window, GW_OWNER) == owner && GetClassNameW(window, name, 32) != 0 && std::wstring_view(name) == kClass;
}

LRESULT CALLBACK PopupWindow::handle_message(HWND window,
                                             UINT message,
                                             WPARAM wparam,
                                             LPARAM lparam) noexcept {
    switch (message) {
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        ValidateRect(window, nullptr);
        return 0;
    case WM_DPICHANGED: // it has the scale of its owner, also on another monitor
        return 0;
    default:
        break;
    }
    WindowElement *owner = owner_of(window);
    if (owner != nullptr) {
        // The popup, and also its owner, can be gone after this call.
        if (auto const result = owner->popup_message(
               window,
               message,
               wparam,
               lparam)) {
            return *result;
        }
    } else if (message == WM_NCHITTEST) {
        return HTTRANSPARENT;
    }
    return DefWindowProcW(
       window,
       message,
       wparam,
       lparam);
}

} // namespace composi::ui

#pragma once

#include "win32.hpp"

namespace composi::ui {

class WindowElement;

/// A native window without a frame that shows a menu or a popover, so that it can go over the edge of the window of the app.
/// It only shows: it never gets the focus, and it gives each event of the pointer to its owner, with a place in the owner.
class PopupWindow {
public:
    PopupWindow(WindowElement &owner,
                wuc::Visual const &content);
    PopupWindow(PopupWindow const &) = delete;
    PopupWindow &operator=(PopupWindow const &) = delete;
    ~PopupWindow();

    /// `frame` is in pixels, from the top left corner of the content of the owner.
    /// The place of the content also counts from there. The popup is visible if the owner is, and if it is not `is_hidden`.
    void place(RECT frame,
               bool is_hidden);

    /// The owner gets no more events. The popup only shows its last picture, and a click goes to what is behind it.
    void disconnect();

    HWND handle() const {
        return handle_;
    }

    /// The window that a popup belongs to, or null after the popup is gone.
    static WindowElement *owner_of(HWND popup) {
        return reinterpret_cast<WindowElement *>(GetWindowLongPtrW(popup, GWLP_USERDATA));
    }

    /// True if the pointer is over a popup of this window.
    static bool is_at_pointer(HWND owner);

private:
    static LRESULT CALLBACK handle_message(HWND window,
                                           UINT message,
                                           WPARAM wparam,
                                           LPARAM lparam) noexcept;

    HWND owner_;
    HWND handle_ = nullptr;
    wuc::Desktop::DesktopWindowTarget target_{nullptr};
    wuc::ContainerVisual root_{nullptr};
};

} // namespace composi::ui

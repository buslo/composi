#pragma once

#include "win32.hpp"

#include "composi/layout/element.hpp"
#include "composi/ui/platform/system_tray.hpp"

#include <functional>
#include <memory>
#include <string>

namespace composi::ui {

/// The element of tray_icon(). It has no place in a window. A hidden window gets the messages of the icon.
class TrayIconElement : public layout::Element {
public:
    explicit TrayIconElement(std::shared_ptr<TrayAnchor> const &anchor);
    ~TrayIconElement() override;

    void set(SystemTrayOptions const &options,
             std::function<void(bool)> click);

protected:
    layout::Size pick_size(layout::Proposal) override {
        return {};
    }

private:
    static LRESULT CALLBACK handle_message(HWND window,
                                           UINT message,
                                           WPARAM wparam,
                                           LPARAM lparam) noexcept;
    void clicked(bool is_secondary) const;

    /// Sends the icon and its text to the taskbar.
    void show(DWORD command) const;
    void load_icon();

    HWND handle_ = nullptr;
    HICON icon_ = nullptr;
    std::shared_ptr<TrayAnchor> anchor_;
    std::string file_;
    std::string tooltip_;
    std::function<void(bool)> click_;
};

} // namespace composi::ui

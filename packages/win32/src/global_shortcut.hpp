#pragma once

#include "win32.hpp"

#include "composi/layout/element.hpp"
#include "composi/ui/menu.hpp"

#include <functional>
#include <optional>

namespace composi::ui {

/// The element of GlobalShortcut(). It has no place in a window. A hidden window gets the message of the key.
class GlobalShortcutElement : public layout::Element {
public:
    GlobalShortcutElement();
    ~GlobalShortcutElement() override;

    void set(Shortcut const &shortcut);
    std::function<void()> action;

protected:
    layout::Size pick_size(layout::Proposal) override {
        return {};
    }

private:
    static LRESULT CALLBACK handle_message(HWND window,
                                           UINT message,
                                           WPARAM wparam,
                                           LPARAM lparam) noexcept;

    HWND handle_ = nullptr;
    std::optional<Shortcut> shortcut_;
};

} // namespace composi::ui

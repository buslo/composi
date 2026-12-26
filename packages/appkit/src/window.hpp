#pragma once

#include "composi/layout/element.hpp"
#include "composi/ui/platform/system_tray.hpp"
#include "composi/ui/run.hpp"

#import <AppKit/AppKit.h>

#include <memory>

@class ComposiWindowView;

namespace composi::ui {

/// The element of Window() and of tray_panel(). It is the root of its own layout, with the size of the native window.
class WindowElement : public layout::Element {
public:
    /// With an `icon`, it is the panel of a SystemTray: it has the size of its content, and it is next to the icon.
    explicit WindowElement(std::shared_ptr<TrayAnchor const> icon = nullptr,
                           TrayPanelKind kind = TrayPanelKind::Content);
    ~WindowElement() override;

    void set(WindowOptions const &options);

    /// Gives a frame to each layer and to each view in the window.
    void update_layout();

    /// Shows the native windows of the menus and of the popovers, if this window is visible.
    void show_popups() const;

    /// Shows the window the first time, and then returns true. `next` is the place for the window after this one.
    bool show_once(NSPoint &next);

    /// Keeps the place and the size for the next time. Call it after each change by the user.
    void keep_place() const;

    /// Handles the close button. Returns true if the native window can close now.
    bool request_close();

    /// False after the user closed a window that has no on_close.
    bool is_open() const {
        return open_;
    }

    /// Finds the elements below the pointer again.
    void report_hover() const;

    bool is_panel() const {
        return icon_ != nullptr;
    }

    /// True while the user clicks on the icon of a panel.
    bool icon_is_pressed() const;

    /// Closes a panel after a click outside of it, but not if the click is on its icon.
    void clicked_outside();

    void appearance_changed();
    NSWindow *window() const;

protected:
    layout::Size pick_size(layout::Proposal proposal) override;
    void place_children(layout::Proposal proposal,
                        layout::Size size) override;

private:
    void make_view();
    void fit_panel();

    WindowOptions options_;
    std::shared_ptr<TrayAnchor const> icon_; // null for a Window
    TrayPanelKind kind_;
    id outside_clicks_ = nil;
    bool shown_ = false;
    bool is_placed_ = false; // a move is now from the user
    bool open_ = true;
    NSWindow *window_;
    ComposiWindowView *view_;
};

} // namespace composi::ui

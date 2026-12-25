#pragma once

#include "composi/layout/element.hpp"
#include "composi/ui/run.hpp"

#import <AppKit/AppKit.h>

@class ComposiWindow;
@class ComposiWindowView;

namespace composi::ui {

/// The element of Window(). It is the root of its own layout, with the size of the native window.
class WindowElement : public layout::Element {
public:
    WindowElement();
    ~WindowElement() override;

    void set(WindowOptions const &options);

    /// Gives a frame to each layer and to each view in the window.
    void update_layout();

    /// Shows the native windows of the menus and of the popovers, if this window is visible.
    void show_popups() const;

    /// Shows the window the first time. `next` is the place for the window after this one.
    void show_once(NSPoint &next);

    /// Handles the close button. Returns true if the native window can close now.
    bool request_close();

    /// False after the user closed a window that has no on_close.
    bool is_open() const {
        return open_;
    }

    /// Finds the elements below the pointer again.
    void report_hover() const;

    void appearance_changed();
    NSWindow *window() const;

protected:
    layout::Size pick_size(layout::Proposal proposal) override;
    void place_children(layout::Proposal proposal,
                        layout::Size size) override;

private:
    WindowOptions options_;
    bool shown_ = false;
    bool open_ = true;
    ComposiWindow *window_;
    ComposiWindowView *view_;
};

} // namespace composi::ui

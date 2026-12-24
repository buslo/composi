#pragma once

#include "compose/appkit/run.hpp"
#include "compose/layout/element.hpp"

#import <AppKit/AppKit.h>

@class ComposeWindow;
@class ComposeWindowView;

namespace compose::appkit {

/// The element of Window(). It is the root of its own layout, with the size of the native window.
class WindowElement : public layout::Element {
public:
    WindowElement();
    ~WindowElement() override;

    void set(WindowOptions const &options);

    /// Gives a frame to each layer and to each view in the window.
    void update_layout();

    /// Shows the window the first time. `next` is the place for the window after this one.
    void show_once(NSPoint &next);

    /// Handles the close button. Returns true if the native window can close now.
    bool request_close();

    /// False after the user closed a window that has no on_close.
    bool is_open() const { return open_; }

    /// Finds the elements below the pointer again.
    void report_hover() const;

    void appearance_changed();
    NSWindow *window() const;

protected:
    layout::Size pick_size(layout::Proposal proposal) override;
    void place_children(layout::Proposal proposal, layout::Size size) override;

private:
    WindowOptions options_;
    bool shown_ = false;
    bool open_ = true;
    ComposeWindow *window_;
    ComposeWindowView *view_;
};

} // namespace compose::appkit

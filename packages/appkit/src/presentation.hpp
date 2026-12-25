#pragma once

#include "composi/ui/platform/overlay.hpp"
#include "pass_view.hpp"
#include "transition.hpp"
#include "visual.hpp"

#include "composi/layout/node.hpp"
#include "composi/ui/presentation.hpp"

#include <cstddef>
#include <functional>
#include <optional>
#include <vector>

@class ComposiOverlayView;
@class ComposiPopup;

namespace composi::ui {

/// The element of Popover, of Sheet, and of Alert: a view around the content of the window, which has the place for a popover.
/// While it is open, its OverlayElement is the second child. The layout and the Placer ignore that one here.
class AnchorElement : public layout::WrapperElement, public Visual {
public:
    ~AnchorElement() override {
        detach(view_);
    }
    NSView *view() const override {
        return view_;
    }
    CALayer *layer() const override {
        return view_.layer;
    }

private:
    ComposiPassView *view_ = [[ComposiPassView alloc] initWithFrame:NSZeroRect];
};

/// Content in front of everything else in a window. A view covers the whole window, so that no click goes behind it.
/// A dialog is in that view. A menu and a popover have their panel in a native window of its own, and can use the whole screen.
/// It is the root of its own layout, and its one child is the panel.
class OverlayElement : public layout::Element, public TransitioningElement {
public:
    explicit OverlayElement(OverlayKind kind);
    ~OverlayElement() override;

    std::function<void()> dismiss;             // writes false to the State
    std::optional<layout::Point> anchor_point; // in the anchor. It replaces the whole anchor
    bool animated = true;                      // false: it opens and closes at once

    /// The view around the panel, in the window of the app or in the popup.
    NSView *view() const;

    /// The view that covers the window of the app. For a dialog, it is the same one.
    NSView *cover() const;

    /// The place of this element in view().
    layout::Point origin() const {
        return origin_;
    }

    /// True for the ones that show their panel in a native window. A dialog belongs into its window.
    bool has_popup() const {
        return kind_ != OverlayKind::Dialog;
    }

    // Each function below with a window also accepts a popup, and then uses its owner.

    /// The overlays below an element, in the order in which they opened.
    static std::vector<OverlayElement *> find_all(layout::Element const &element);

    /// Takes the overlays that are not in `shown` out of the window. Their anchor is in a hidden part of it, and they come back with it.
    static void hide_others(NSWindow *window,
                            std::vector<OverlayElement *> const &shown);

    /// The front overlay of a window, or null.
    static OverlayElement *front(NSWindow *window);

    /// The one that gets the keys: the popup in front, or the window itself.
    static NSWindow *key_window(NSWindow *window);

    /// False for a view behind another overlay in the same native window. Each native window keeps its own focus.
    static bool accepts_focus(NSResponder *responder);

    /// True if a view is behind the front overlay of its window. It then gets no click, no key, and no hover.
    static bool covers(NSView *view);

    /// True if a view is inside a menu.
    static bool is_in_menu(NSView *view);

    NSAccessibilityRole native_role() const;

    /// The next move_focus() gives the focus to `view`, if nothing else in its window has it.
    static void give_back_focus(NSView *view);

    /// Moves the focus into each new overlay, and back to its old place after an overlay is gone.
    static void move_focus();

    /// Closes the front overlay if it is a popover or a menu. Returns false if there is none.
    static bool escape(NSWindow *window);

    /// Closes the menus of a window, for example because the user goes to another app.
    static void close_menus(NSWindow *window);

    /// Gives a frame to the panel, and to its popup. The anchor must have its place in the window.
    void update_layout(NSWindow *window);

    /// Shows the popups if their window is visible. One behind a dialog is hidden, because the dialog is in the window behind it.
    static void show_popups(NSWindow *window);

    /// Finds the elements in the popups below the pointer again.
    static void report_hover(NSWindow *window);

    void animate_in_once() override;
    double start_exit() override;
    NSView *transition_view() const override {
        return view();
    }

    /// A click at a point of the screen that no view of the panel wants.
    void clicked(NSPoint on_screen);

    /// The frame of the panel on the screen.
    NSRect panel_on_screen() const;

protected:
    layout::Size pick_size(layout::Proposal proposal) override {
        return {proposal.width.value_or(0), proposal.height.value_or(0)};
    }
    void place_children(layout::Proposal proposal,
                        layout::Size size) override;

private:
    bool is_menu() const {
        return kind_ == OverlayKind::Menu || kind_ == OverlayKind::SubMenu;
    }
    bool has_in_panel(NSPoint on_screen) const {
        return NSPointInRect(on_screen, panel_on_screen());
    }
    ComposiPopup *take_popup();

    OverlayKind kind_;
    std::size_t number_;           // a later one is in front
    NSView *anchor_ = nil;         // find_all() sets it
    __weak NSWindow *owner_ = nil; // the window of the app
    NSRect space_ = NSZeroRect;    // the place of this element on the screen
    layout::Rect anchor_frame_;    // in this element
    layout::Point origin_;
    bool is_leaving_ = false;        // the view stays for its way out
    bool has_focus_ = false;         // it got the focus once
    __weak NSView *old_focus_ = nil; // the view with the focus before it opened
    ComposiOverlayView *view_;
    ComposiOverlayView *cover_;
    ComposiPopup *popup_ = nil; // the first layout creates it
};

} // namespace composi::ui

#pragma once

#include "compose/ui/platform/overlay.hpp"
#include "pass_view.hpp"
#include "transition.hpp"
#include "visual.hpp"

#include "compose/layout/node.hpp"
#include "compose/ui/presentation.hpp"

#include <cstddef>
#include <functional>
#include <optional>
#include <vector>

@class ComposeOverlayView;

namespace compose::ui {

/// The element of Popover, of Sheet, and of Alert: a view around the content of the window, which has the place for a popover.
/// While it is open, its OverlayElement is the second child. The layout and the Placer ignore that one here.
class AnchorElement : public layout::WrapperElement, public Visual {
public:
    ~AnchorElement() override { detach(view_); }
    NSView *view() const override { return view_; }
    CALayer *layer() const override { return view_.layer; }

private:
    ComposePassView *view_ = [[ComposePassView alloc] initWithFrame:NSZeroRect];
};

/// Content in front of everything else in a window. Its view covers the whole window, so that no click goes behind it.
/// It is the root of its own layout, and its one child is the panel.
class OverlayElement : public layout::Element, public TransitioningElement {
public:
    explicit OverlayElement(OverlayKind kind);
    ~OverlayElement() override;

    std::function<void()> dismiss;           // writes false to the State
    std::optional<layout::Point> anchor_point; // in the anchor. It replaces the whole anchor

    NSView *view() const;

    /// The overlays below an element, in the order in which they opened.
    static std::vector<OverlayElement *> find_all(layout::Element const &element);

    /// The front overlay of a window, or null.
    static OverlayElement *front(NSWindow *window);

    /// True if a view is behind the front overlay of its window. It then gets no click, no key, and no hover.
    static bool covers(NSView *view);

    /// True if a view is inside a menu.
    static bool is_in_menu(NSView *view);

    NSAccessibilityRole native_role() const;

    /// Moves the focus into each new overlay, and back to its old place after an overlay is gone.
    static void move_focus();

    /// Closes the front overlay if it is a popover or a menu. Returns false if there is none.
    static bool escape(NSWindow *window);

    /// Gives a frame to the panel. The anchor must have its place in the window.
    void update_layout(layout::Size window);

    void animate_in_once() override;
    double start_exit() override;
    NSView *transition_view() const override { return view(); }

    /// A click at a point that no view of the panel wants.
    void clicked(NSPoint point);

protected:
    layout::Size pick_size(layout::Proposal proposal) override { return {proposal.width.value_or(0), proposal.height.value_or(0)}; }
    void place_children(layout::Proposal proposal, layout::Size size) override;

private:
    bool is_menu() const { return kind_ == OverlayKind::Menu || kind_ == OverlayKind::SubMenu; }
    bool has_in_panel(NSPoint point) const;

    OverlayKind kind_;
    std::size_t number_;             // a later one is in front
    NSView *anchor_ = nil;           // find_all() sets it
    layout::Rect anchor_frame_;      // in the window
    bool is_leaving_ = false; // the view stays for its way out
    bool has_focus_ = false;         // it got the focus once
    __weak NSView *old_focus_ = nil; // the view with the focus before it opened
    ComposeOverlayView *view_;
};

} // namespace compose::ui

#pragma once

#include "composi/ui/platform/overlay.hpp"
#include "popup.hpp"
#include "transition.hpp"
#include "visual.hpp"

#include "composi/layout/node.hpp"
#include "composi/ui/presentation.hpp"

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace composi::ui {

/// The element of Popover, of Sheet, and of Alert: a part around the content of the window, which has the place for a popover.
/// While it is open, its OverlayElement is the second child. The layout and the Placer ignore that one here.
class AnchorElement : public layout::WrapperElement, public ContainerPart {};

/// Content in front of everything else in a window. It covers the whole window, so that no click goes behind it.
/// A menu and a popover cover the whole screen around the window, and show their panel in a native window of its own.
/// It is the root of its own layout, and its one child is the panel.
class OverlayElement : public layout::Element, public Visual, public TransitioningElement {
public:
    explicit OverlayElement(OverlayKind kind);
    ~OverlayElement() override;

    std::function<void()> dismiss;     // writes false to the State
    std::optional<Point> anchor_point; // in the anchor. It replaces the whole anchor
    bool animated = true;              // false: it opens and closes at once

    wuc::ContainerVisual visual() const override {
        return visual_;
    }
    Hits hits() const override {
        return Hits::All;
    }
    bool takes_press() const override {
        return true;
    }
    bool press(Pointer const &pointer) override;
    bool secondary_press(Pointer const &pointer) override {
        return press(pointer);
    }
    bool wheel(Point,
               bool) override {
        return true;
    }

    // It has the focus if the panel has no other place for it. Tab goes only to the content.
    bool accepts_focus() const override {
        return true;
    }
    bool takes_focus_from_click() const override {
        return false;
    }
    bool is_tab_stop() const override {
        return false;
    }

    /// The overlays below an element, in the order in which they opened.
    static std::vector<OverlayElement *> find_all(layout::Element const &element);

    /// The front overlay of a window, or null.
    static OverlayElement *front(WindowElement const &window);

    /// True if a Visual is behind the front overlay of its window. It then gets no click, no key, and no hover.
    static bool covers(Visual const &visual);

    /// The next move_focus() gives the focus to `visual`, if nothing else in its window has it.
    static void give_back_focus(std::weak_ptr<Visual *> visual);

    /// Moves the focus into each new overlay, and back to its old place after an overlay is gone.
    static void move_focus();

    /// Closes the front overlay if it is a popover or a menu. Returns false if there is none.
    static bool escape(WindowElement const &window);

    /// Closes the menus of a window, for example because the user goes to another app.
    static void close_menus(WindowElement const &window);

    /// Gives a frame to the panel. The anchor must have its place in the window.
    void update_layout(WindowElement &window);

    /// Moves the native window to the panel. Call it after the Placer.
    /// It is hidden while a later dialog is open, because that one is in the window behind it.
    void place_popup(bool is_hidden);

    /// True if a popover is open in the window. It follows a move of the window.
    static bool has_popover(WindowElement const &window);

    PopupWindow const *popup() const {
        return popup_.get();
    }

    void animate_in_once() override;
    double start_exit() override;

    OverlayKind kind() const {
        return kind_;
    }
    bool is_menu() const {
        return kind_ == OverlayKind::Menu || kind_ == OverlayKind::SubMenu;
    }

    /// True for the ones that show their panel in a native window. A dialog belongs into its window.
    bool has_popup() const {
        return kind_ != OverlayKind::Dialog;
    }

protected:
    /// Closes its native window. It gets a new one and the focus when it comes back.
    void left_window() override {
        popup_.reset();
        has_focus_ = false;
    }
    Size pick_size(layout::Proposal proposal) override {
        return {proposal.width.value_or(0), proposal.height.value_or(0)};
    }
    void place_children(layout::Proposal proposal,
                        Size size) override;

private:
    bool has_in_panel(Point point) const {
        return contains(children()[0]->frame(), point);
    }

    OverlayKind kind_;
    std::size_t number_;                // a later one is in front
    AnchorElement *anchor_ = nullptr;   // find_all() sets it
    Rect anchor_frame_;                 // in this element
    bool has_focus_ = false;            // it got the focus once
    std::weak_ptr<Visual *> old_focus_; // the one with the focus before it opened
    wuc::SpriteVisual visual_ = Graphics::get().compositor().CreateSpriteVisual();
    std::shared_ptr<PopupWindow> popup_; // shared with the task that closes it after the way out
};

} // namespace composi::ui

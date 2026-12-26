#pragma once

#include "caption_buttons.hpp"
#include "visual.hpp"

#include "composi/layout/element.hpp"
#include "composi/layout/node.hpp"
#include "composi/ui/input.hpp"
#include "composi/ui/platform/system_tray.hpp"
#include "composi/ui/run.hpp"

#include <memory>
#include <optional>
#include <string>
#include <vector>

struct IRawElementProviderSimple;

namespace composi::ui {

class DraggableElement;
class WindowDropTarget;

/// The menus of the MenuBar below the title bar of a window.
class WindowMenuElement : public layout::WrapperElement {};

/// The element of Window() and of tray_panel(). It is the root of its own layout, with the size of the native window.
/// Windows sends each event to the one native window, and this class finds the Visual for it.
class WindowElement : public layout::Element {
public:
    /// With an `icon`, it is the panel of a SystemTray: it has the size of its content, and it is next to the icon.
    explicit WindowElement(std::shared_ptr<TrayAnchor const> icon = nullptr,
                           TrayPanelKind kind = TrayPanelKind::Content);
    ~WindowElement() override;

    void set(WindowOptions const &options);

    /// Gives a frame to each visual in the window.
    void update_layout();

    void show_once();

    /// Keeps the place and the size for the next time. Call it after each change by the user.
    void keep_place() const;

    /// Handles the close button. For a panel, also a click outside of it and Escape.
    void request_close();

    /// False after the user closed a window that has no on_close.
    bool is_open() const {
        return open_;
    }

    bool is_panel() const {
        return icon_ != nullptr;
    }

    HWND handle() const {
        return handle_;
    }
    double scale() const {
        return scale_;
    }
    Size size() const; // of the content, in points
    bool has_title_bar() const {
        return options_.title_bar;
    }
    ShownChildren &shown_children() {
        return children_;
    }

    // The pointer. Each place is in points, from the top left corner of the content.
    Visual *hit(Point at);
    void pointer_moved(std::optional<Point> at,
                       WPARAM keys = 0);
    void pointer_pressed(Point at,
                         int clicks = 1,
                         WPARAM keys = 0);
    void pointer_released(Point at,
                          WPARAM keys = 0);
    void secondary_pressed(Point at);
    void wheel_turned(Point at,
                      Point distance,
                      bool smooth);

    /// Ends a press without a click, for example because a drag starts.
    void cancel_press();

    /// Finds the elements below the pointer again.
    void report_hover();

    // The keyboard.
    /// `message` is the one that has the key. A text input needs it. Returns true if something used the key.
    bool key_pressed(KeyPress const &press,
                     MSG const &message);
    Visual *focused() const {
        return focused_;
    }
    /// The ring is visible only after a key moved the focus.
    void set_focus(Visual *visual,
                   bool from_keyboard = false);
    void move_focus(bool forward);
    Visual *first_tab_stop(layout::Element const &element) const;
    void update_focus_ring();
    bool is_active() const {
        return active_;
    }

    /// Removes a Visual that goes away from the values above.
    void forget(Visual &visual);

    /// The same for a Visual that stays alive but is hidden now. It first loses its press and its focus.
    void release(Visual &visual);

    /// Draws everything again, after a change of the colors of the system or of the graphics card.
    void redraw();

    IDropTarget *drop_target() const; // also for its popups

    /// Handles a message of a popup of this window as if it is its own. Empty if the popup must handle it.
    std::optional<LRESULT> popup_message(HWND popup,
                                         UINT message,
                                         WPARAM wparam,
                                         LPARAM lparam);

    com_ptr<::IRawElementProviderSimple> &accessibility() {
        return accessibility_;
    }
    Point to_screen(Point at) const; // in pixels
    Point from_screen(POINT at) const;

protected:
    layout::Size pick_size(layout::Proposal proposal) override;
    void place_children(layout::Proposal proposal,
                        layout::Size size) override;

private:
    class Tooltip;

    /// Runs Ctrl+Z, Ctrl+Y, and Ctrl+Shift+Z in the history of an Undoable. Returns false for another key, or without a history.
    bool change_history(KeyPress const &press) const;

    static LRESULT CALLBACK handle_message(HWND window,
                                           UINT message,
                                           WPARAM wparam,
                                           LPARAM lparam) noexcept;
    LRESULT message(UINT message,
                    WPARAM wparam,
                    LPARAM lparam);
    LRESULT hit_frame(LPARAM lparam);
    bool caption_message(UINT message,
                         WPARAM wparam,
                         LPARAM lparam);
    SIZE window_size(Size content) const; // in pixels, with the frame around the content
    void resize(Size content);
    void apply_theme();
    void update_app();

    /// Shows the window at its last place. Returns false if there is none.
    bool show_at_last_place() const;
    Point point(LPARAM lparam) const;
    bool moves_window(Point at);
    void start_drag(Point at);
    void give_focus_back(bool active);
    LRESULT text_message(UINT message,
                         WPARAM wparam,
                         LPARAM lparam);
    void track_leave(DWORD flags);
    void show_cursor();
    bool open_menu();

    /// Gives a panel the size of its content, and puts it next to the icon.
    void fit_panel();
    DWORD style() const;
    DWORD extended_style() const;

    std::shared_ptr<TrayAnchor const> icon_; // null for a Window
    TrayPanelKind kind_;
    WindowOptions options_;
    bool shown_ = false;
    bool is_placed_ = false; // a move is now from the user
    bool open_ = true;
    bool active_ = false;
    double scale_ = 1;
    HWND handle_ = nullptr;
    wuc::Desktop::DesktopWindowTarget target_{nullptr};
    wuc::SpriteVisual root_ = Graphics::get().compositor().CreateSpriteVisual();
    wuc::ContainerVisual content_ = Graphics::get().compositor().CreateContainerVisual();
    ShownChildren children_{content_};
    CaptionButtons buttons_;

    std::optional<Point> pointer_; // or nothing outside of the window
    Visual *pressed_ = nullptr;    // the one that used the press
    Point press_start_;
    DraggableElement *draggable_ = nullptr; // a press can become a drag of this one
    bool is_pressed_ = false;
    bool tracks_leave_ = false;
    DWORD last_click_ = 0; // the time of the last press
    int clicks_ = 0;

    Visual *focused_ = nullptr;
    bool ring_is_on_ = false; // the focus came from the keyboard
    std::unique_ptr<struct FocusRing> ring_;
    wuc::ContainerVisual ring_parent_{nullptr};

    std::vector<Visual *> path(Point at);
    std::unique_ptr<Tooltip> tooltip_;
    com_ptr<WindowDropTarget> drop_target_;
    com_ptr<::IRawElementProviderSimple> accessibility_;
};

} // namespace composi::ui

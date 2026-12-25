#pragma once

#include "motion_values.hpp"
#include "win32.hpp"

#include "composi/layout/geometry.hpp"
#include "composi/ui/effects.hpp"
#include "composi/ui/input.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace composi::ui {

using layout::Point;
using layout::Rect;
using layout::Size;

class WindowElement;

/// The pixels of one point in the window whose layout runs now. A text input needs it before it has its frame.
inline double layout_scale = 1;

inline Point operator+(Point a,
                       Point b) {
    return {a.x + b.x, a.y + b.y};
}
inline Point operator-(Point a,
                       Point b) {
    return {a.x - b.x, a.y - b.y};
}
inline bool contains(Rect const &rect,
                     Point at) {
    return at.x >= rect.origin.x && at.y >= rect.origin.y && at.x < rect.origin.x + rect.size.width && at.y < rect.origin.y + rect.size.height;
}
Rect intersection(Rect const &a,
                  Rect const &b);

/// The composition visuals inside one container, in their paint order.
class ShownChildren {
public:
    explicit ShownChildren(wuc::ContainerVisual const &container)
        : container_(container) {}

    /// Makes `next` the children, and changes only what is different.
    void set(std::vector<wuc::Visual> next);

    /// Keeps `visual` in its place for its way out, although `next` does not have it anymore.
    void leave(wuc::Visual const &visual);
    void remove_leaving(wuc::Visual const &visual);

    /// Stops the way out of a visual that is in the next set() again. Returns false if none runs.
    bool stop_leaving(wuc::Visual const &visual) {
        return std::erase(leaving_, visual) > 0;
    }

    /// A pointer that is empty after this object is gone.
    std::weak_ptr<ShownChildren *> weak() const {
        return alive_;
    }

private:
    wuc::ContainerVisual container_;
    std::vector<wuc::Visual> shown_;
    std::vector<wuc::Visual> leaving_;
    std::shared_ptr<ShownChildren *> alive_ = std::make_shared<ShownChildren *>(this);
};

/// The pointer, from the top left corner of the Visual that gets it.
struct Pointer {
    Point at;
    WPARAM keys = 0; // the MK_ flags of the message
    int clicks = 1;
};

/// The part of an element that the user sees or clicks. Windows knows only the window, so the window finds the Visual of
/// an event itself, and gives it to the ones around it until one of them uses it.
/// An element without this class, such as a Row, exists only for the layout.
class Visual {
public:
    Visual() = default;
    Visual(Visual const &) = delete;
    Visual &operator=(Visual const &) = delete;
    virtual ~Visual();

    virtual wuc::ContainerVisual visual() const = 0;

    /// The visual that gets the ones of the children.
    virtual wuc::ContainerVisual content() const {
        return visual();
    }

    /// Sets the frame. The Placer calls it after each layout, with a frame on whole pixels.
    void place(WindowElement &window,
               Visual *parent,
               Rect const &rect,
               double scale,
               Motion motion);

    /// Forgets the window, because an element around this one is hidden. The next place() sets it again.
    void leave_window();

    WindowElement *window() const {
        return window_;
    } // null before the first layout, and while it is hidden
    Visual *parent() const {
        return parent_;
    } // null for the outermost one
    Rect const &rect() const {
        return rect_;
    } // in the content of the parent
    double scale() const {
        return scale_;
    } // the pixels of one point
    ShownChildren &shown_children();

    /// The place of the content in this Visual. A scroll changes it.
    virtual Point content_offset() const {
        return {};
    }

    Rect rect_in_window() const;

    /// The part of rect_in_window() that no scroll and no clip hides.
    Rect visible_rect() const;
    bool is_inside(Visual const &outer) const;

    /// A pointer that is empty after this Visual is gone.
    std::weak_ptr<Visual *> weak() const {
        return alive_;
    }

    // The pointer.
    enum class Hits {
        Nothing,  // a picture. A click goes to what is behind it
        Children, // only the parts inside it
        All
    };
    virtual Hits hits() const {
        return Hits::Nothing;
    }
    virtual bool has_point(Point at) const {
        return contains({{}, rect_.size}, at);
    }
    virtual bool cuts_content() const {
        return false;
    }

    /// True if the press at this place is for this Visual, and does not move the window.
    virtual bool takes_press() const {
        return false;
    }

    /// Returns true if it used the press. It then gets drag() and release(), also outside of its frame, or cancel_press().
    virtual bool press(Pointer const & /*pointer*/) {
        return false;
    }
    virtual void drag(Pointer const & /*pointer*/) {}
    virtual void release(Pointer const & /*pointer*/) {}
    virtual void cancel_press() {}
    virtual bool secondary_press(Pointer const & /*pointer*/) {
        return false;
    }

    /// `distance` is in points, to the right and down. A wheel with steps is `smooth`, and a touchpad already is by itself.
    /// Returns true if it used the wheel.
    virtual bool wheel(Point /*distance*/, bool /*smooth*/) {
        return false;
    }

    /// True if a part of this Visual is in front of its content at this place, such as a scroll bar.
    virtual bool covers_content(Point /*at*/) const {
        return false;
    }

    /// False if a drag that starts here never moves a Draggable around it.
    virtual bool lets_drag_out() const {
        return true;
    }

    /// The help text at the pointer.
    virtual std::string tooltip() const {
        return {};
    }
    virtual std::optional<CursorShape> cursor(Point /*at*/) const {
        return std::nullopt;
    }

    // The keyboard.
    virtual bool accepts_focus() const {
        return false;
    }
    virtual bool takes_focus_from_click() const {
        return accepts_focus();
    }
    virtual bool is_tab_stop() const {
        return accepts_focus();
    }
    virtual bool shows_focus_ring() const {
        return false;
    }
    virtual void focus_changed(bool /*focused*/) {}

    /// Returns true if it used the key.
    virtual bool key(KeyPress const & /*press*/) {
        return false;
    }

    /// True if a text input uses this key. The window then gives it the message, after key() returned false.
    virtual bool takes_key(KeyPress const & /*press*/) const {
        return false;
    }

    /// For a text input: a key, a character, or a message of an input method. Empty if it is not for this Visual.
    virtual std::optional<LRESULT> text_message(MSG const & /*message*/) {
        return std::nullopt;
    }

    /// Does the same as a click, for a Shortcut. Returns false if the element has no click or is disabled.
    virtual bool activate() {
        return false;
    }

    /// Draws again, after a change of the light or dark mode, or on a new graphics device.
    virtual void redraw() {}

protected:
    /// True if the visual can have a size between two others, for an animation. A text cannot, because it would stretch.
    virtual bool can_resize() const {
        return false;
    }

    /// True for a text. Its size changes at once, so an animation keeps the edge or the center that stays in place.
    virtual bool keeps_alignment() const {
        return false;
    }

    /// The space around the frame that the visual needs to draw, in points.
    virtual double bleed() const {
        return 0;
    }

    /// Runs in leave_window().
    virtual void left_window() {}

    /// Runs after each layout, when the frame and the scale are new.
    virtual void placed(Motion /*motion*/) {}

    float pixels(double points) const {
        return static_cast<float>(points * scale_);
    }

private:
    WindowElement *window_ = nullptr;
    Visual *parent_ = nullptr;
    Rect rect_;
    double scale_ = 1;
    wuc::Visual placed_{nullptr}; // the one that has the values below
    Moving<float3> offset_;
    Moving<float2> size_;
    std::unique_ptr<ShownChildren> children_;
    wuc::Visual children_of_{nullptr};
    std::shared_ptr<Visual *> alive_ = std::make_shared<Visual *>(this);
};

/// A Visual that has only a container for the ones inside it.
class ContainerPart : public Visual {
public:
    wuc::ContainerVisual visual() const override {
        return visual_;
    }
    Hits hits() const override {
        return Hits::Children;
    }

private:
    wuc::ContainerVisual visual_ = Graphics::get().compositor().CreateContainerVisual();
};

/// The same with a second container for the content. A motion can move that one, while the Placer moves the outer one.
class MovingPart : public ContainerPart {
public:
    MovingPart() {
        visual().Children().InsertAtTop(inner_);
    }
    wuc::ContainerVisual content() const override {
        return inner_;
    }

private:
    wuc::ContainerVisual inner_ = Graphics::get().compositor().CreateContainerVisual();
};

/// A picture that Direct2D draws.
class Surface {
public:
    Surface();
    wuc::SpriteVisual const &sprite() const {
        return sprite_;
    }

    /// `pixels` is the size of the surface.
    void draw(SIZE pixels,
              std::function<void(ID2D1DeviceContext5 &)> const &paint);

    /// How the picture fills the sprite. Without a call, it keeps its size.
    void stretch(wuc::CompositionStretch how) {
        brush_.Stretch(how);
    }

private:
    wuc::CompositionDrawingSurface surface_{nullptr};
    wuc::CompositionSurfaceBrush brush_{nullptr};
    wuc::SpriteVisual sprite_{nullptr};
};

} // namespace composi::ui

#pragma once

#include "visual.hpp"

#include <array>
#include <optional>

namespace composi::ui {

/// The minimize, maximize, and close buttons of a window without a title bar. Windows does not draw them for such a window.
/// The window reports their places as parts of the frame, so that the snap layouts of Windows 11 work.
class CaptionButtons {
public:
    CaptionButtons();

    wuc::Visual visual() const {
        return container_;
    }

    /// Sets the frame of all three together.
    void place(Rect const &rect,
               double scale,
               bool is_maximized);
    void redraw();

    /// HTMINBUTTON, HTMAXBUTTON, or HTCLOSE, or nothing.
    std::optional<LRESULT> hit(Point at) const;

    /// The button below the pointer, as a value of hit().
    void set_hovered(std::optional<LRESULT> button);
    std::optional<LRESULT> pressed;

private:
    void draw(std::size_t index);

    wuc::ContainerVisual container_{nullptr};
    std::array<Surface, 3> surfaces_;
    Rect rect_;
    double scale_ = 0;
    bool is_maximized_ = false;
    std::optional<LRESULT> hovered_;
};

} // namespace composi::ui

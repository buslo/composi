#include "clip.hpp"

#include "outline.hpp"

#include <utility>
#include <variant>

namespace composi::ui {

bool ClipElement::has_point(Point at) const {
    BOOL inside = FALSE;
    make_geometry(
       shape_,
       rect().size,
       1)
       ->FillContainsPoint(
          {static_cast<float>(at.x), static_cast<float>(at.y)},
          nullptr,
          &inside);
    return inside != FALSE;
}

void ClipElement::placed(Motion motion) {
    Size const size = rect().size;
    if (!std::exchange(changed_, false) && size == size_ && drawn_scale_ == scale()) {
        return;
    }
    size_ = size;
    drawn_scale_ = scale();
    wuc::Compositor const &compositor = Graphics::get().compositor();
    auto const radius = corner_radius(shape_, size);
    if (!radius) {
        rect_.reset();
        visual().Clip(compositor.CreateGeometricClip(make_composition_geometry(
           shape_,
           size,
           scale())));
        return;
    }
    if (!rect_) {
        rect_.emplace();
        visual().Clip(compositor.CreateGeometricClip(rect_->geometry));
    }
    Rect const frame = shape_frame(shape_, size);
    rect_->set(
       {pixels(frame.origin.x), pixels(frame.origin.y)},
       {pixels(frame.size.width), pixels(frame.size.height)},
       pixels(*radius),
       motion);
}

} // namespace composi::ui

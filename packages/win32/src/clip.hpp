#pragma once

#include "moving_shape.hpp"
#include "visual.hpp"

#include "composi/layout/node.hpp"
#include "composi/ui/shape.hpp"

#include <optional>

namespace composi::ui {

/// The element of Clip. It cuts the clicks to the shape too.
class ClipElement : public layout::WrapperElement, public ContainerPart {
public:
    void set(Shape next) {
        shape_ = std::move(next);
        changed_ = true;
    }

    bool cuts_content() const override {
        return true;
    }
    bool has_point(Point at) const override;

protected:
    bool can_resize() const override {
        return true;
    }
    void placed(Motion motion) override;

private:
    Shape shape_;
    bool changed_ = true;
    Size size_;
    double drawn_scale_ = 0;
    std::optional<RoundRect> rect_; // or nothing for a Path
};

} // namespace composi::ui

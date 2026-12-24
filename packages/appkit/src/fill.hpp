#pragma once

#include "visual.hpp"

#include "compose/appkit/widgets.hpp"
#include "compose/layout/element.hpp"

#include <optional>

namespace compose::appkit {

/// The element of Fill(). A shape that is a rectangle with round corners uses no path, because that is faster.
class FillElement : public layout::Element, public Visual {
public:
    ~FillElement() override;

    void set(Shape const &shape, Color const &color, std::optional<Border> const &border);

    CALayer *layer() const override { return layer_; }
    void placed() override;

protected:
    Size pick_size(Proposal proposal) override;

private:
    Shape shape_;
    Color color_;
    std::optional<Border> border_;
    bool changed_ = true;
    CGSize size_ = CGSizeZero; // the size at the last placed()
    CAShapeLayer *layer_ = [CAShapeLayer layer];
};

} // namespace compose::appkit

#pragma once

#include "visual.hpp"

#include "compose/appkit/widgets.hpp"
#include "compose/layout/element.hpp"

#include <optional>

@class ComposeMaterialView;

namespace compose::appkit {

/// A Border with the color of the current theme.
struct Line {
    Color color;
    double width = 1;
};

/// The element of Fill(). A shape that is a rectangle with round corners uses no path, because that is faster.
/// It is a view only for a material, because AppKit has no layer for that effect.
class FillElement : public layout::Element, public Visual {
public:
    ~FillElement() override;

    void set(Shape const &shape, Paint const &paint, std::optional<Line> const &line);

    NSView *view() const override;
    CALayer *layer() const override;
    bool can_resize() const override { return view_ == nil; }
    void placed() override;

protected:
    Size pick_size(Proposal proposal) override;

private:
    Shape shape_;
    Paint paint_;
    std::optional<Line> line_;
    bool changed_ = true;
    CGSize size_ = CGSizeZero;                   // the size at the last placed()
    CAShapeLayer *layer_ = [CAShapeLayer layer]; // only the border for a material
    ComposeMaterialView *view_ = nil;            // nil for a color
};

} // namespace compose::appkit

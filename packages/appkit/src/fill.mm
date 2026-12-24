#include "fill.hpp"

#include "outline.hpp"

#include <algorithm>
#include <optional>
#include <utility>
#include <variant>

namespace compose::appkit {
namespace {

id native(Color const &color) { return CFBridgingRelease(CGColorCreateSRGB(color.red, color.green, color.blue, color.alpha)); }

} // namespace

FillElement::~FillElement() { [layer_ removeFromSuperlayer]; }

void FillElement::set(Shape const &shape, Color const &color, std::optional<Border> const &border) {
    shape_ = shape;
    color_ = color;
    border_ = border;
    changed_ = true;
}

void FillElement::placed() {
    CGSize const size = layer_.bounds.size;
    if (!std::exchange(changed_, false) && CGSizeEqualToSize(size, size_)) {
        return;
    }
    size_ = size;
    id const fill = native(color_);
    id const line = native(border_ ? border_->color : Color{.alpha = 0});
    double const width = border_ ? border_->width : 0;
    std::optional<double> const radius = corner_radius(shape_, size);

    layer_.cornerRadius = radius.value_or(0);
    layer_.backgroundColor = radius ? (__bridge CGColorRef) fill : nullptr;
    layer_.borderColor = (__bridge CGColorRef) line;
    layer_.borderWidth = radius ? width : 0;

    CGPathRef const path = radius ? nullptr : create_path(shape_, size);
    layer_.path = path;
    CGPathRelease(path);
    layer_.fillColor = (__bridge CGColorRef) fill;
    layer_.strokeColor = (__bridge CGColorRef) line;
    layer_.lineWidth = width;
}

Size FillElement::pick_size(Proposal proposal) {
    if (std::holds_alternative<Circle>(shape_) && (proposal.width || proposal.height)) {
        double const side = std::min(proposal.width.value_or(kInfinity), proposal.height.value_or(kInfinity));
        return {side, side};
    }
    return {proposal.width.value_or(10), proposal.height.value_or(10)};
}

} // namespace compose::appkit

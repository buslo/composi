#include "outline.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <variant>

namespace composi::ui {

std::optional<double> corner_radius(Shape const &shape,
                                    CGSize size) {
    double const half = std::min(size.width, size.height) / 2;
    if (std::holds_alternative<Rectangle>(shape)) {
        return 0;
    }
    if (auto const *rounded = std::get_if<RoundedRectangle>(&shape)) {
        return std::clamp(
           rounded->radius,
           0.0,
           half);
    }
    if (std::holds_alternative<Capsule>(shape)) {
        return half;
    }
    // The frames move to whole pixels, so a square can lose or get one point on one side.
    if (std::holds_alternative<Circle>(shape) && std::abs(size.width - size.height) <= 1) {
        return half;
    }
    return std::nullopt;
}

CGPathRef create_path(Shape const &shape,
                      CGSize size) {
    if (auto const radius = corner_radius(shape, size)) {
        return CGPathCreateWithRoundedRect(
           CGRectMake(
              0,
              0,
              size.width,
              size.height),
           *radius,
           *radius,
           nullptr);
    }
    if (std::holds_alternative<Circle>(shape)) {
        double const side = std::min(size.width, size.height);
        return CGPathCreateWithEllipseInRect(
           CGRectMake(
              (size.width - side) / 2,
              (size.height - side) / 2,
              side,
              side),
           nullptr);
    }
    Outline outline;
    std::get<Path>(shape).draw(outline, {size.width, size.height});
    CGMutablePathRef path = CGPathCreateMutable();
    for (Outline::Step const &step : outline.steps()) {
        auto const &[a, b, c] = step.points;
        switch (step.kind) {
        case Outline::Kind::Move:
            CGPathMoveToPoint(
               path,
               nullptr,
               a.x,
               a.y);
            break;
        case Outline::Kind::Line:
            CGPathAddLineToPoint(
               path,
               nullptr,
               a.x,
               a.y);
            break;
        case Outline::Kind::Curve:
            CGPathAddCurveToPoint(
               path,
               nullptr,
               a.x,
               a.y,
               b.x,
               b.y,
               c.x,
               c.y);
            break;
        case Outline::Kind::Close:
            CGPathCloseSubpath(path);
            break;
        }
    }
    return path;
}

} // namespace composi::ui

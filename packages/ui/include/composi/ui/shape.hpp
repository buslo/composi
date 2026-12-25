#pragma once

#include "composi/layout/geometry.hpp"

#include <array>
#include <functional>
#include <span>
#include <variant>
#include <vector>

/// A shape is a value without a size and without a color. Fill() paints it, and Clip cuts an element to it.
namespace composi::ui {

using namespace composi::layout;

/// A shape with square corners.
struct Rectangle {};

/// A shape with round corners.
struct RoundedRectangle {
    double radius = 0;
};

/// The largest circle that fits, in the center.
struct Circle {};

/// A rectangle with round ends.
struct Capsule {};

/// Collects the lines of a Path. A point is relative to the top left corner.
class Outline {
public:
    enum class Kind {
        Move,
        Line,
        Curve,
        Close
    };
    struct Step {
        Kind kind;
        std::array<Point, 3> points = {}; // a Curve has two control points and its end, and the others have only their end
    };

    Outline &move_to(Point to) {
        return add({Kind::Move, {to}});
    }
    Outline &line_to(Point to) {
        return add({Kind::Line, {to}});
    }
    Outline &curve_to(Point control1,
                      Point control2,
                      Point to) {
        return add({
            Kind::Curve,
            {
                control1,
                control2,
                to,
            },
        });
    }
    Outline &close() {
        return add({Kind::Close});
    }

    std::span<Step const> steps() const {
        return steps_;
    }

private:
    Outline &add(Step step) {
        steps_.push_back(step);
        return *this;
    }
    std::vector<Step> steps_;
};

/// Your own shape: `Path{[](Outline &line, Size size) { line.move_to({0, 0}).line_to({size.width, 0}) ... .close(); }}`.
struct Path {
    std::function<void(Outline &, Size)> draw;
};

using Shape = std::variant<Rectangle, RoundedRectangle, Circle, Capsule, Path>;

} // namespace composi::ui

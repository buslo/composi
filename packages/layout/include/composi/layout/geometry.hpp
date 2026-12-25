#pragma once

#include <limits>
#include <optional>

namespace composi::layout {

inline constexpr double kInfinity = std::numeric_limits<double>::infinity();

/// A place, in points from the top left corner.
struct Point {
    double x = 0;
    double y = 0;
    bool operator==(Point const &) const = default;
};

/// A width and a height, in points.
struct Size {
    double width = 0;
    double height = 0;
    bool operator==(Size const &) const = default;
};

/// A place and a size.
struct Rect {
    Point origin;
    Size size;
    bool operator==(Rect const &) const = default;
};

/// The space that a parent offers. An empty value asks for the ideal size.
/// Zero asks for the smallest size, and kInfinity asks for the largest size.
struct Proposal {
    std::optional<double> width;
    std::optional<double> height;

    Proposal() = default;
    Proposal(std::optional<double> w,
             std::optional<double> h)
        : width(w),
          height(h) {}
    Proposal(Size size)
        : width(size.width),
          height(size.height) {}
    bool operator==(Proposal const &) const = default;
};

/// A direction, for a scroll or a split.
enum class Axis {
    Horizontal,
    Vertical
};

/// The place of a child in a space that is larger than the child.
enum class Align {
    Start,
    Center,
    End
};

/// Returns the offset that puts `length` into `space`.
constexpr double aligned(Align align,
                         double space,
                         double length) {
    switch (align) {
    case Align::Start:
        return 0;
    case Align::Center:
        return (space - length) / 2;
    case Align::End:
        return space - length;
    }
    return 0;
}

/// A place in a rectangle: `{Align::End, Align::Start}` is the top right corner.
struct Alignment {
    Align x = Align::Center;
    Align y = Align::Center;

    Point place(Size space,
                Size content) const {
        return {aligned(
                   x,
                   space.width,
                   content.width),
                aligned(
                   y,
                   space.height,
                   content.height)};
    }
};

} // namespace composi::layout

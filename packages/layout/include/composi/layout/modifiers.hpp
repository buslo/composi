#pragma once

#include "composi/layout/geometry.hpp"

#include "composi/composition/chain.hpp"
#include "composi/composition/node_builder.hpp"

#include <optional>
#include <utility>

/// Each modifier puts a new element around the element on its left. The order is thus visible:
///   Text("a") | Padding{8} | Background{...}   the background is behind the padding too
///   Text("a") | Background{...} | Padding{8}   the padding is outside the background
namespace composi::layout {

/// Adds empty space around the content.
struct Padding {
    double left, top, right, bottom;

    Padding(double all)
        : Padding(all, all) {}
    Padding(double x,
            double y)
        : Padding(
             x,
             y,
             x,
             y) {}
    Padding(double l,
            double t,
            double r,
            double b)
        : left(l),
          top(t),
          right(r),
          bottom(b) {}
};

/// Sets the size on one or both axes: `Frame{.width = 200}`. kInfinity takes all the space that the parent offers.
/// The limits apply to that size, or to the size that the content picks: `Frame{.max_width = 300}` is as wide as
/// its content, up to 300. `Frame{.width = kInfinity, .max_width = 300}` fills the space, up to 300.
/// A minimum wins over a smaller maximum. `align` places the content in the frame.
struct Frame {
    std::optional<double> width = {};
    std::optional<double> height = {};
    std::optional<double> min_width = {};
    std::optional<double> min_height = {};
    std::optional<double> max_width = {};
    std::optional<double> max_height = {};
    Alignment align = {};
};

/// Puts `content` behind the element. It gets the size of the element, and it does not change that size.
struct Background {
    Alignment align;
    NodeBuilder content;

    Background(NodeBuilder c)
        : content(std::move(c)) {}
    Background(Alignment a,
               NodeBuilder c)
        : align(a),
          content(std::move(c)) {}
};

/// Puts `content` in front of the element, with the same rules: `Overlay{{Align::End, Align::Start}, [] { Badge(); }}`.
struct Overlay {
    Alignment align;
    NodeBuilder content;

    Overlay(NodeBuilder c)
        : content(std::move(c)) {}
    Overlay(Alignment a,
            NodeBuilder c)
        : align(a),
          content(std::move(c)) {}
};

Chain operator|(Chain chain,
                Padding padding);
Chain operator|(Chain chain,
                Frame frame);
Chain operator|(Chain chain,
                Background background);
Chain operator|(Chain chain,
                Overlay overlay);

} // namespace composi::layout

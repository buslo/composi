#pragma once

#include "win32.hpp"

#include "composi/ui/shape.hpp"

#include <optional>

namespace composi::ui {

/// The radius of the corners if `shape` is a rectangle with round corners at this size, or nothing.
std::optional<double> corner_radius(Shape const &shape,
                                    Size size);

/// The frame of the shape in a frame of this size. Only a Circle can be smaller.
Rect shape_frame(Shape const &shape,
                 Size size);

/// The outline for Direct2D, with all lengths times `scale`.
com_ptr<ID2D1Geometry> make_geometry(Shape const &shape,
                                     Size size,
                                     double scale);

/// The same for a visual.
wuc::CompositionGeometry make_composition_geometry(Shape const &shape,
                                                   Size size,
                                                   double scale);

} // namespace composi::ui

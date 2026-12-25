#pragma once

#include "composi/ui/shape.hpp"

#import <QuartzCore/QuartzCore.h>

#include <optional>

namespace composi::ui {

/// The corner radius that gives `shape` to a plain layer of this size, or nothing if the shape needs a path.
std::optional<double> corner_radius(Shape const &shape,
                                    CGSize size);

/// The outline of `shape` in a layer of this size. The caller releases it.
CGPathRef create_path(Shape const &shape,
                      CGSize size);

} // namespace composi::ui

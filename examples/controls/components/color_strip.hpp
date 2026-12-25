#pragma once

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"

namespace controls {

using namespace composi;
using namespace composi::ui;

/// A control that is made only of our own primitives: drag it, or use the arrow keys.
extern Component<void(State<double> hue)> const color_strip;

} // namespace controls

#pragma once

#include "compose/appkit/widgets.hpp"

#include "compose/composition/component.hpp"
#include "compose/reactive/state.hpp"

namespace controls {

using namespace compose;
using namespace compose::appkit;

/// A control that is made only of our own primitives: drag it, or use the arrow keys.
extern Component<void(State<double> hue)> const color_strip;

} // namespace controls

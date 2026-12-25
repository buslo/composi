#pragma once

#include "compose/ui/widgets.hpp"

#include "compose/composition/component.hpp"
#include "compose/reactive/state.hpp"

namespace controls {

using namespace compose;
using namespace compose::ui;

/// The form with all the controls.
extern Component<void(State<bool> locked)> const settings;

} // namespace controls

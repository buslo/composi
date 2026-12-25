#pragma once

#include "compose/appkit/widgets.hpp"

#include "compose/composition/component.hpp"
#include "compose/reactive/state.hpp"

namespace controls {

using namespace compose;
using namespace compose::appkit;

/// The content of the sheet that changes the password.
extern Component<void(State<bool> open)> const password_sheet;

} // namespace controls

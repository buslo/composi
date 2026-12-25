#pragma once

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"

namespace controls {

using namespace composi;
using namespace composi::ui;

/// The content of the sheet that changes the password.
extern Component<void(State<bool> open)> const password_sheet;

} // namespace controls

#pragma once

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"

namespace controls {

using namespace composi;
using namespace composi::ui;

/// The session of the queries. The form saves to a server, but there is none.
struct NoServer {};

/// The form with all the controls.
extern Component<void(State<bool> locked)> const settings;

} // namespace controls

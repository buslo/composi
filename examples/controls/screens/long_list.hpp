#pragma once

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

namespace controls {

using namespace composi;
using namespace composi::ui;

/// A list with a filter. A click on a row opens its screen, and a way back finds the list as it was.
extern Component<void()> const long_list;

} // namespace controls

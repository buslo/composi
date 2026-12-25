#pragma once

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

namespace controls {

using namespace composi;
using namespace composi::ui;

/// A list with a filter. A click on a row opens its screen, next to the list in a wide window and in front of it in a small one.
extern Component<void()> const long_list;

} // namespace controls

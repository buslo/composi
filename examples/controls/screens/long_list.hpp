#pragma once

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

namespace controls {

using namespace composi;
using namespace composi::ui;

/// A list with a filter. Both stay as they are while another tab is visible.
extern Component<void()> const long_list;

} // namespace controls

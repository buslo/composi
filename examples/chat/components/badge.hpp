#pragma once

#include "compose/appkit/widgets.hpp"

#include "compose/composition/component.hpp"

namespace chat {

using namespace compose;
using namespace compose::appkit;

/// The number of unread messages.
extern Component<void(int count)> const badge;

} // namespace chat

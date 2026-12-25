#pragma once

#include "model.hpp"

#include "compose/appkit/widgets.hpp"

#include "compose/composition/component.hpp"

namespace chat {

using namespace compose;
using namespace compose::appkit;

/// The channels of a server, and the panel of the user.
extern Component<void(ServerPtr server)> const sidebar;

} // namespace chat

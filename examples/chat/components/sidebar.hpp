#pragma once

#include "model.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

namespace chat {

using namespace composi;
using namespace composi::ui;

/// The channels of a server, and the panel of the user.
extern Component<void(ServerPtr server)> const sidebar;

} // namespace chat

#pragma once

#include "model.hpp"

#include "compose/appkit/widgets.hpp"

#include "compose/composition/component.hpp"
#include "compose/reactive/state.hpp"

#include <vector>

namespace chat {

using namespace compose;
using namespace compose::appkit;

/// The servers, at the left edge.
extern Component<void(std::vector<ServerPtr> servers, State<ServerPtr> open)> const server_rail;

} // namespace chat

#pragma once

#include "model.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"

#include <vector>

namespace chat {

using namespace composi;
using namespace composi::ui;

/// The servers, at the left edge.
extern Component<void(std::vector<ServerPtr> servers, State<ServerPtr> open)> const server_rail;

} // namespace chat

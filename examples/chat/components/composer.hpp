#pragma once

#include "model.hpp"

#include "compose/appkit/widgets.hpp"

#include "compose/composition/component.hpp"
#include "compose/reactive/state.hpp"

namespace chat {

using namespace compose;
using namespace compose::appkit;

/// The input for a new message.
extern Component<void(ChannelPtr channel, State<bool> focused)> const composer;

} // namespace chat

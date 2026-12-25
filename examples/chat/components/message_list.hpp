#pragma once

#include "model.hpp"

#include "compose/appkit/widgets.hpp"

#include "compose/composition/component.hpp"
#include "compose/reactive/state.hpp"

namespace chat {

using namespace compose;
using namespace compose::appkit;

/// The messages of a channel, between the header and the input.
extern Component<void(ChannelPtr channel, State<bool> members, State<bool> light, State<bool> writing)> const message_list;

} // namespace chat

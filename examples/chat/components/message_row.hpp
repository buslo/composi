#pragma once

#include "model.hpp"

#include "compose/appkit/widgets.hpp"

#include "compose/composition/component.hpp"

namespace chat {

using namespace compose;
using namespace compose::appkit;

/// One message. `first` is true if the message before it is from another person.
extern Component<void(ChannelPtr channel, Message message, bool first)> const message_row;

} // namespace chat

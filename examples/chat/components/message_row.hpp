#pragma once

#include "model.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

namespace chat {

using namespace composi;
using namespace composi::ui;

/// One message. `first` is true if the message before it is from another person.
extern Component<void(ChannelPtr channel, Message message, bool first)> const message_row;

} // namespace chat

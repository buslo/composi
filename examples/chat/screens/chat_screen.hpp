#pragma once

#include "compose/appkit/widgets.hpp"

#include "compose/composition/component.hpp"

namespace chat {

using namespace compose;
using namespace compose::appkit;

/// The servers, the channels, the messages, and the members.
extern Component<void()> const chat_screen;

} // namespace chat

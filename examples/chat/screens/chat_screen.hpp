#pragma once

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

namespace chat {

using namespace composi;
using namespace composi::ui;

/// The servers, the channels, the messages, and the members.
extern Component<void()> const chat_screen;

} // namespace chat

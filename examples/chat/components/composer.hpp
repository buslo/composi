#pragma once

#include "model.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"

namespace chat {

using namespace composi;
using namespace composi::ui;

/// The input for a new message.
extern Component<void(ChannelPtr channel, State<bool> focused)> const composer;

} // namespace chat

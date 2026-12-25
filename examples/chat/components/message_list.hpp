#pragma once

#include "model.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"

namespace chat {

using namespace composi;
using namespace composi::ui;

/// The messages of a channel, between the header and the input.
extern Component<void(ChannelPtr channel, State<bool> members, State<bool> light, State<bool> writing)> const message_list;

} // namespace chat

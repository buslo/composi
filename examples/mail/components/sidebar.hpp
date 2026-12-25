#pragma once

#include "model.hpp"

#include "compose/appkit/widgets.hpp"

#include "compose/composition/component.hpp"

namespace mail {

using namespace compose;
using namespace compose::appkit;

/// The folders, and the button for a new message.
extern Component<void(Mailbox box)> const sidebar;

} // namespace mail

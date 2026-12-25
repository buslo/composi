#pragma once

#include "model.hpp"

#include "compose/appkit/widgets.hpp"

#include "compose/composition/component.hpp"

namespace mail {

using namespace compose;
using namespace compose::appkit;

/// The folders, the messages, and the reader. The editor opens in front of them.
extern Component<void(Mailbox box)> const mail_screen;

} // namespace mail

#pragma once

#include "model.hpp"

#include "compose/appkit/widgets.hpp"

#include "compose/composition/component.hpp"

namespace mail {

using namespace compose;
using namespace compose::appkit;

/// The open message, with its actions.
extern Component<void(Mailbox box)> const reader;

} // namespace mail

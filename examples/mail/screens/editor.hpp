#pragma once

#include "model.hpp"

#include "compose/appkit/widgets.hpp"

#include "compose/composition/component.hpp"

namespace mail {

using namespace compose;
using namespace compose::appkit;

/// The content of the sheet that writes a message.
extern Component<void(Mailbox box)> const editor;

} // namespace mail

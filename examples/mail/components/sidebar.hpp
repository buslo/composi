#pragma once

#include "mailbox.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

namespace mail {

using namespace composi;
using namespace composi::ui;

/// The folders, and the button for a new message.
extern Component<void(Mailbox box)> const sidebar;

} // namespace mail

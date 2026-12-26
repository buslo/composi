#pragma once

#include "mailbox.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

namespace mail {

using namespace composi;
using namespace composi::ui;

/// The newest unread messages, for the window at the icon in the menu bar.
extern Component<void(Mailbox box)> const tray_screen;

} // namespace mail

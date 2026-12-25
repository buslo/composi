#pragma once

#include "mailbox.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

namespace mail {

using namespace composi;
using namespace composi::ui;

/// The folders, the messages, and the reader. The editor opens in front of them.
extern Component<void(Mailbox box)> const mail_screen;

} // namespace mail

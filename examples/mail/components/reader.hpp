#pragma once

#include "mailbox.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

namespace mail {

using namespace composi;
using namespace composi::ui;

/// One message, with its actions.
extern Component<void(Mailbox box, int id)> const reader;

/// What is in the place of the reader while no message is open.
extern Component<void()> const no_mail;

} // namespace mail

#pragma once

#include "mailbox.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

namespace mail {

using namespace composi;
using namespace composi::ui;

/// The content of the sheet that writes a message.
extern Component<void(Mailbox box)> const editor;

} // namespace mail

#pragma once

#include "model.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

namespace mail {

using namespace composi;
using namespace composi::ui;

/// The open message, with its actions.
extern Component<void(Mailbox box)> const reader;

} // namespace mail

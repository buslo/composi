#pragma once

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

namespace chat {

using namespace composi;
using namespace composi::ui;

/// The number of unread messages.
extern Component<void(int count)> const badge;

} // namespace chat

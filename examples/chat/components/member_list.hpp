#pragma once

#include "compose/ui/widgets.hpp"

#include "compose/composition/component.hpp"

namespace chat {

using namespace compose;
using namespace compose::ui;

/// The people, with a search.
extern Component<void()> const member_list;

} // namespace chat

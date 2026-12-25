#pragma once

#include "compose/appkit/widgets.hpp"

#include "compose/composition/component.hpp"

namespace chat {

using namespace compose;
using namespace compose::appkit;

/// The people, with a search.
extern Component<void()> const member_list;

} // namespace chat

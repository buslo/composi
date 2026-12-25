#pragma once

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

namespace chat {

using namespace composi;
using namespace composi::ui;

/// The people, with a search.
extern Component<void()> const member_list;

} // namespace chat

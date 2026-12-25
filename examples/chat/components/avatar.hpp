#pragma once

#include "compose/appkit/widgets.hpp"

#include "compose/composition/component.hpp"

#include <cstddef>

namespace chat {

using namespace compose;
using namespace compose::appkit;

/// The initials of a person, with a dot for the status. `around` is the color behind the avatar.
extern Component<void(std::size_t person, double size, ColorStyle around)> const avatar;

} // namespace chat

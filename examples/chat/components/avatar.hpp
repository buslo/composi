#pragma once

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

#include <cstddef>

namespace chat {

using namespace composi;
using namespace composi::ui;

/// The initials of a person, with a dot for the status. `around` is the color behind the avatar.
extern Component<void(std::size_t person, double size, ColorStyle around)> const avatar;

} // namespace chat

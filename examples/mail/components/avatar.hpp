#pragma once

#include "compose/appkit/widgets.hpp"

#include "compose/composition/component.hpp"

#include <string>

namespace mail {

using namespace compose;
using namespace compose::appkit;

/// The first letter of the name, with a color that depends on the name.
extern Component<void(std::string name, double size)> const avatar;

} // namespace mail

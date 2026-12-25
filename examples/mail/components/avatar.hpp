#pragma once

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

#include <string>

namespace mail {

using namespace composi;
using namespace composi::ui;

/// The first letter of the name, with a color that depends on the name.
extern Component<void(std::string name, double size)> const avatar;

} // namespace mail

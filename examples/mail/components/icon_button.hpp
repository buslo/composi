#pragma once

#include "compose/appkit/widgets.hpp"

#include "compose/composition/component.hpp"

#include <functional>
#include <string>

namespace mail {

using namespace compose;
using namespace compose::appkit;

/// An icon with a click. `label` is its tooltip, and its name for VoiceOver.
extern Component<void(char const *file, std::string label, bool active, std::function<void()> action)> const icon_button;

} // namespace mail

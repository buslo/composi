#pragma once

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

#include <functional>
#include <string>

namespace notes {

using namespace composi;
using namespace composi::ui;

/// An icon with a click. `label` is its tooltip, and its name for VoiceOver.
extern Component<void(char const *file, std::string label, bool active, std::function<void()> action)> const icon_button;

} // namespace notes

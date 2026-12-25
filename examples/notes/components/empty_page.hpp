#pragma once

#include "composi/composition/component.hpp"

#include <string>

namespace notes {

using namespace composi;

/// An icon and a short text in the center of a page without content.
extern Component<void(char const *file, std::string text)> const empty_page;

} // namespace notes

#pragma once

#include "composi/composition/component.hpp"

#include <functional>
#include <string>

namespace mail {

using namespace composi;

/// The text of an error in the center, with a button that tries again.
extern Component<void(std::string text, std::function<void()> retry)> const problem_page;

} // namespace mail

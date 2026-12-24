#pragma once

#include "compose/composition/chain.hpp"
#include "compose/layout/geometry.hpp"

#include <functional>

namespace compose::appkit {

/// Runs `action` on a right click, or on a click with control. The point counts from the top left corner of the element.
struct SecondaryClick {
    std::function<void(layout::Point)> action;
};
Chain operator|(Chain chain, SecondaryClick click);

} // namespace compose::appkit

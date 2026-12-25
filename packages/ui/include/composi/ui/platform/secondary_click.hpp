#pragma once

#include "composi/composition/chain.hpp"
#include "composi/layout/geometry.hpp"

#include <functional>

namespace composi::ui {

/// Runs `action` on a right click, or on a click with control. The point counts from the top left corner of the element.
struct SecondaryClick {
    std::function<void(layout::Point)> action;
};
Chain operator|(Chain chain,
                SecondaryClick click);

} // namespace composi::ui

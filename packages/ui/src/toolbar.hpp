#pragma once

#include "composi/ui/toolbar.hpp"

#include "composi/composition/chain.hpp"

#include <vector>

namespace composi::ui {

/// The buttons in one row, with the "…" menu for the ones without space.
Chain toolbar_items(std::vector<ToolbarItem> items);

} // namespace composi::ui

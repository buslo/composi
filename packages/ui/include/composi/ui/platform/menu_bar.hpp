#pragma once

#include "composi/composition/chain.hpp"
#include "composi/composition/node_builder.hpp"

#include <string>

namespace composi::ui {

/// One title of a MenuBar that is inside a window. A click opens its menu below it.
Chain menu_title(std::string title,
                 NodeBuilder content);

} // namespace composi::ui

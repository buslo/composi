#pragma once

#include "composi/composition/chain.hpp"
#include "composi/composition/node_builder.hpp"

#include <functional>
#include <string>

namespace composi::ui {

/// The rows of an open menu, with the keys and the pointer. `close` closes the whole menu, and `back` closes only this level.
void menu_panel(NodeBuilder const &content,
                std::function<void()> const &close,
                std::function<void()> const &back);

/// One title of a MenuBar that is inside a window. A click opens its menu below it.
Chain menu_title(std::string title,
                 NodeBuilder content);

} // namespace composi::ui

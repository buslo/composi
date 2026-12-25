#pragma once

#include "composi/composition/chain.hpp"
#include "composi/composition/node_builder.hpp"
#include "composi/reactive/state.hpp"

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace composi::ui {

/// A Picker with PickerStyle::Menu. It is a Menu() with the choices as its items.
Chain picker_menu(std::vector<std::string> labels,
                  std::function<std::optional<std::size_t>()> selected,
                  std::function<void(std::size_t)> select);

/// Shows a menu below `button` while `open` is true. An item closes it.
Chain menu_below(Chain button,
                 State<bool> open,
                 NodeBuilder content);

/// One choice of PickerStyle::Segments, and one tab of TabViewStyle::Segments.
void segment(std::function<Chain()> const &label,
             bool on);

} // namespace composi::ui

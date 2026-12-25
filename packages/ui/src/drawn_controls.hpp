#pragma once

#include "composi/composition/chain.hpp"

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace composi::ui {

/// A Picker with PickerStyle::Menu. It is a Menu() with the choices as its items.
Chain picker_menu(std::vector<std::string> labels, std::function<std::optional<std::size_t>()> selected, std::function<void(std::size_t)> select);

} // namespace composi::ui

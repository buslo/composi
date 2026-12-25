#pragma once

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

namespace controls {

using namespace composi;
using namespace composi::ui;

/// The files of the home folder in a Table. Enter or a double click opens a folder.
extern Component<void()> const file_table;

} // namespace controls

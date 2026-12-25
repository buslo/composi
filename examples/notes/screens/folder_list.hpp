#pragma once

#include "model.hpp"

#include "composi/composition/component.hpp"

namespace notes {

/// The first screen, which is the sidebar in a wide window.
extern Component<void(Notebook book)> const folder_list;

} // namespace notes

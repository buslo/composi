#pragma once

#include "model.hpp"

#include "composi/composition/component.hpp"

namespace notes {

/// The top of the window, in place of the title bar of the system. The user can drag the window here.
extern Component<void(Notebook book)> const title_bar;

} // namespace notes

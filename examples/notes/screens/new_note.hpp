#pragma once

#include "model.hpp"

#include "composi/composition/component.hpp"

namespace notes {

/// A note that is not in the notebook yet. A way back throws it away.
extern Component<void(Notebook book, Folder folder)> const new_note;

} // namespace notes

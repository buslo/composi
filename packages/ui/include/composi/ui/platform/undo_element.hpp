#pragma once

#include "composi/layout/element.hpp"
#include "composi/layout/node.hpp"
#include "composi/ui/undo.hpp"

#include <optional>

namespace composi::ui {

/// The element of Undoable. The platform finds it when the user presses the keys, or opens the Edit menu.
class UndoElement : public layout::WrapperElement {
public:
    std::optional<UndoHistory> history;

    /// Returns the first history at or below `root`, or null. `root` is the front overlay of a window, or the window.
    static UndoHistory const *find(layout::Element const &root);
};

} // namespace composi::ui

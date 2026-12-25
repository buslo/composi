#pragma once

#include "visual.hpp"

#include "composi/layout/node.hpp"
#include "composi/ui/widgets.hpp"

#include <optional>

namespace composi::ui {

/// The element of WindowDragBox. The window reports it to Windows as its title bar, so Windows does the rest.
class DragBoxElement : public layout::WrapperElement, public ContainerPart {
public:
    DragBoxElement();
    ~DragBoxElement() override;

    std::optional<Alignment> window_buttons;

    Hits hits() const override { return Hits::All; }

    /// True if `window` has a drag box. Then the other parts of the window do not move it.
    static bool is_in(WindowElement const &window);

    /// The frame of the window buttons in the window, or nothing if no box has a place for them.
    static std::optional<Rect> buttons_in(WindowElement const &window);

protected:
    Size pick_size(Proposal proposal) override;
};

} // namespace composi::ui

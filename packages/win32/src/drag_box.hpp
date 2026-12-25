#pragma once

#include "visual.hpp"

#include "composi/layout/node.hpp"
#include "composi/ui/widgets.hpp"

namespace composi::ui {

/// The element of WindowDragBox. The window reports it to Windows as its title bar, so Windows does the rest.
class DragBoxElement : public layout::WrapperElement, public ContainerPart {
public:
    DragBoxElement();
    ~DragBoxElement() override;

    Hits hits() const override {
        return Hits::All;
    }

    /// True if `window` has a drag box. Then the other parts of the window do not move it.
    static bool is_in(WindowElement const &window);

    /// Keeps the content of each box clear of the window buttons. Returns true if a layout must follow.
    /// `origin` is the place of `element` in the window. The layout must be done, but not the Placer.
    static bool avoid(layout::Element const &element,
                      Rect const &buttons,
                      Point origin = {});

protected:
    Size pick_size(Proposal proposal) override;
    void place_children(Proposal proposal,
                        Size size) override;

private:
    double inset_ = 0; // at the right side
};

} // namespace composi::ui

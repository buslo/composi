#pragma once

#include "visual.hpp"

#include "composi/layout/node.hpp"

#include <functional>
#include <optional>

namespace composi::ui {

/// The element of Hovered. It knows if the pointer is on its frame. A click goes through it.
class HoverElement : public layout::WrapperElement, public ContainerPart {
public:
    HoverElement();
    ~HoverElement() override;

    /// `hovered` is the committed value of the State. `report` writes a new value to it.
    void set(bool hovered,
             std::function<void(bool)> report);

    /// Writes each change in `window` to its State. `pointer` is the place in the window, or nothing if the pointer is outside.
    static void report_all(WindowElement &window,
                           std::optional<Point> pointer);

private:
    std::function<void(bool)> report_;
    bool state_ = false; // the value of the State, as far as this element knows
};

} // namespace composi::ui

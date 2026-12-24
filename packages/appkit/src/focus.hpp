#pragma once

#include "compose/layout/node.hpp"

#include <functional>

namespace compose::appkit {

/// The element of Focused: it keeps the State and the focus of its content the same.
class FocusElement : public layout::WrapperElement {
public:
    FocusElement();
    ~FocusElement() override;

    /// `focused` is the committed value of the State. `report` writes a new value to it.
    void set(bool focused, std::function<void(bool)> report);

    /// Moves the focus where a State changed since the last call. The views must be in their windows.
    static void apply_all();

    /// Writes each change of the focus to its State.
    static void report_all();

private:
    std::function<void(bool)> report_;
    bool state_ = false;   // the value of the State, as far as this element knows
    bool changed_ = false; // the app changed the State, and the focus did not follow yet
};

} // namespace compose::appkit

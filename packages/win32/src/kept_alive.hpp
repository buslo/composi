#pragma once

#include "visual.hpp"

#include "composi/layout/node.hpp"
#include "composi/ui/animation.hpp"

#include <memory>
#include <optional>

namespace composi::ui {

/// The element of KeptAlive. It has its own container, so that the whole content can move.
class KeptAlivePart : public layout::KeptAliveElement, public MovingPart {
public:
    std::optional<AsymmetricTransition> transition;
    std::weak_ptr<Visual *> focus; // the one that had the focus before this element was hidden

    /// Starts the way out. Call it while the element still has its window.
    void start_hide();

    /// Starts the way in. Call it after place(). `was_leaving` is true if the way out still ran.
    void come_back(bool was_leaving);

private:
    float2 size() const {
        return {pixels(rect().size.width), pixels(rect().size.height)};
    }
};

} // namespace composi::ui

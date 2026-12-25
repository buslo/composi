#pragma once

#include "composi/layout/node.hpp"
#include "composi/ui/animation.hpp"

#include <optional>

namespace composi::ui {

/// The element of Animated. It has no visual: it tells the Placer that the next frames must move.
class AnimatedElement : public layout::WrapperElement {
public:
    void set(Animated const &animated);

    /// The options, if the value changed since the last call.
    std::optional<AnimationOptions> take();

private:
    std::optional<Animated> animated_;
    bool changed_ = false;
};

} // namespace composi::ui

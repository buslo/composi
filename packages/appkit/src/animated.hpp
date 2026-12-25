#pragma once

#include "visual.hpp"

#include "composi/layout/node.hpp"
#include "composi/ui/animation.hpp"

#include <optional>
#include <utility>
#include <vector>

namespace composi::ui {

/// Sets the duration, the curve, and the delay of an animation for `layer`.
void set_timing(CAAnimation *animation,
                CALayer *layer,
                AnimationOptions const &options);

/// The element of Animated. It has no layer: it tells the Placer that the next frames must move.
class AnimatedElement : public layout::WrapperElement {
public:
    void set(Animated const &animated);

    /// The options, if the value changed since the last call.
    std::optional<AnimationOptions> take();

private:
    std::optional<Animated> animated_;
    bool changed_ = false;
};

/// The look of one Visual before the Placer changes it. animate() then moves its layer from there to the new look.
/// The layer has its final values at once. Each animation only adds the distance that is left, so a new one can start before the old one ends.
class OldLook {
public:
    explicit OldLook(Visual const &visual);
    void animate(Visual const &visual,
                 AnimationOptions const &options) const;

private:
    CALayer *layer_;
    bool was_visible_; // false for a new element
    CGRect frame_;
    double opacity_;
    double corner_radius_;
    double border_width_;
    id path_;
    NSDictionary<NSString *, id> *colors_;             // as the user sees them now
    std::vector<std::pair<CALayer *, CGPoint>> parts_; // with their old places
};

} // namespace composi::ui

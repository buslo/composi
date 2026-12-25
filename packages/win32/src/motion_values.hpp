#pragma once

#include "graphics.hpp"

#include "composi/ui/animation.hpp"

#include <optional>

namespace composi::ui {

/// How a value goes to its new state, or null if it goes there at once.
using Motion = AnimationOptions const *;

wuc::CompositionEasingFunction easing(Curve curve);

/// The time and the curve of `options`, on any animation with key frames.
void set_timing(wuc::KeyFrameAnimation const &animation,
                AnimationOptions const &options);

/// One property of a composition object that can move. The compositor runs the motion, so the app has no work during it.
/// It remembers its last target: an equal value does not stop a motion, and a new motion starts from what the user sees.
template <class T>
class Moving {
public:
    /// `set` writes the property without a motion. `from` replaces the visible value as the start.
    template <class Set>
    void write(wuc::CompositionObject const &object,
               wchar_t const *name,
               T const &value,
               Motion motion,
               Set const &set,
               std::optional<T> const &from = {}) {
        if (target_ == value && !from) {
            return;
        }
        if (motion != nullptr && target_ && motion->duration > 0) {
            start(
               object,
               name,
               value,
               *motion,
               from);
            is_moving_ = true;
        } else {
            if (is_moving_) {
                object.StopAnimation(name);
                is_moving_ = false;
            }
            set(value);
        }
        target_ = value;
    }

    std::optional<T> const &target() const {
        return target_;
    }

private:
    static void start(wuc::CompositionObject const &object,
                      wchar_t const *name,
                      T const &value,
                      AnimationOptions const &options,
                      std::optional<T> const &from);

    std::optional<T> target_;
    bool is_moving_ = false;
};

} // namespace composi::ui

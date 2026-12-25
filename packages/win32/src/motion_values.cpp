#include "motion_values.hpp"

#include <chrono>

namespace composi::ui {
namespace {

auto make_animation(float) {
    return Graphics::get().compositor().CreateScalarKeyFrameAnimation();
}
auto make_animation(float2) {
    return Graphics::get().compositor().CreateVector2KeyFrameAnimation();
}
auto make_animation(float3) {
    return Graphics::get().compositor().CreateVector3KeyFrameAnimation();
}
auto make_animation(WinColor) {
    return Graphics::get().compositor().CreateColorKeyFrameAnimation();
}

} // namespace

wuc::CompositionEasingFunction easing(Curve curve) {
    wuc::Compositor const &compositor = Graphics::get().compositor();
    switch (curve) {
    case Curve::EaseInOut:
        return compositor.CreateCubicBezierEasingFunction({0.42F, 0}, {0.58F, 1});
    case Curve::EaseOut:
        return compositor.CreateCubicBezierEasingFunction({0, 0}, {0.58F, 1});
    case Curve::Linear:
        break;
    }
    return compositor.CreateLinearEasingFunction();
}

void set_timing(wuc::KeyFrameAnimation const &animation,
                AnimationOptions const &options) {
    using Span = winrt::Windows::Foundation::TimeSpan;
    animation.Duration(std::chrono::duration_cast<Span>(std::chrono::duration<double>(options.duration)));
    if (options.delay > 0) {
        animation.DelayTime(std::chrono::duration_cast<Span>(std::chrono::duration<double>(options.delay)));
        animation.DelayBehavior(wuc::AnimationDelayBehavior::SetInitialValueBeforeDelay); // the old look until the start
    }
}

template <class T>
void Moving<T>::start(wuc::CompositionObject const &object,
                      wchar_t const *name,
                      T const &value,
                      AnimationOptions const &options,
                      std::optional<T> const &from) {
    auto const animation = make_animation(value);
    if (from) {
        animation.InsertKeyFrame(0, *from);
    }
    animation.InsertKeyFrame(
       1,
       value,
       easing(options.curve));
    set_timing(animation, options);
    object.StartAnimation(name, animation);
}

template class Moving<float>;
template class Moving<float2>;
template class Moving<float3>;
template class Moving<WinColor>;

} // namespace composi::ui

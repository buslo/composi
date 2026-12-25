#include "transition.hpp"

#include "loop.hpp"
#include "window.hpp"

#include "composi/layout/node.hpp"

#include <memory>
#include <utility>

namespace composi::ui {
namespace {

/// `from` is empty for a start from what the user sees.
void start(wuc::Visual const &target,
           wchar_t const *name,
           auto const &animation,
           auto const *from,
           auto const &to,
           AnimationOptions const &options) {
    if (from != nullptr) {
        animation.InsertKeyFrame(0, *from);
    }
    animation.InsertKeyFrame(
       1,
       to,
       easing(options.curve));
    set_timing(animation, options);
    target.StartAnimation(name, animation);
}

class TransitionElement : public layout::WrapperElement, public MovingPart, public TransitioningElement {
public:
    AsymmetricTransition transition;

    void animate_in_once() override {
        if (std::exchange(is_inserted, false) && can_animate(*this)) {
            animate_in(
               content(),
               transition.enter,
               size(),
               scale());
        }
    }
    double start_exit() override {
        AnimationOptions const &options = transition.exit.animation;
        if (options.duration <= 0) {
            return 0;
        }
        animate_out(
           content(),
           transition.exit,
           size(),
           scale());
        return options.delay + options.duration;
    }

private:
    float2 size() const {
        return {pixels(rect().size.width), pixels(rect().size.height)};
    }
};

struct TransitionNode : layout::WrapperNode {
    AsymmetricTransition transition;
    TransitionNode(NodePtr node,
                   AsymmetricTransition t)
        : WrapperNode(std::move(node)),
          transition(t) {}
    std::unique_ptr<layout::Element> make_element() const override {
        return std::make_unique<TransitionElement>();
    }
    void update(layout::Element &element) const override {
        static_cast<TransitionElement &>(element).transition = transition;
    }
};

void animate(wuc::Visual const &target,
             Transition const &transition,
             float2 size,
             double scale,
             bool in,
             bool from_shown) {
    if (transition.animation.duration <= 0) {
        return;
    }
    wuc::Compositor const &compositor = Graphics::get().compositor();
    auto const factor = static_cast<float>(transition.scale);
    float const visible = 1;
    float const faded = static_cast<float>(transition.opacity);
    float3 const normal{1, 1, 1};
    float3 const scaled{
        factor,
        factor,
        1,
    };
    float3 const still{0, 0, 0};
    float3 const moved{
        static_cast<float>(transition.offset.x * scale + transition.offset_fraction.x * size.x),
        static_cast<float>(transition.offset.y * scale + transition.offset_fraction.y * size.y),
        0,
    };
    bool const has_start = in && !from_shown;
    target.CenterPoint({
        size.x / 2,
        size.y / 2,
        0,
    });
    // The way in can still run when the way out starts, so the way out has no first value.
    start(
       target,
       L"Opacity",
       compositor.CreateScalarKeyFrameAnimation(),
       has_start ? &faded : nullptr,
       in ? visible : faded,
       transition.animation);
    start(
       target,
       L"Scale",
       compositor.CreateVector3KeyFrameAnimation(),
       has_start ? &scaled : nullptr,
       in ? normal : scaled,
       transition.animation);
    if (moved != still || from_shown) {
        start(
           target,
           L"Offset",
           compositor.CreateVector3KeyFrameAnimation(),
           has_start ? &moved : nullptr,
           in ? still : moved,
           transition.animation);
    }
}

} // namespace

bool can_animate(Visual const &visual) {
    return visual.window() != nullptr && IsWindowVisible(visual.window()->handle()) != 0 && motion_is_on();
}

void animate_in(wuc::Visual const &target,
                Transition const &transition,
                float2 size,
                double scale,
                bool from_shown) {
    animate(
       target,
       transition,
       size,
       scale,
       true,
       from_shown);
}
void animate_out(wuc::Visual const &target,
                 Transition const &transition,
                 float2 size,
                 double scale) {
    animate(
       target,
       transition,
       size,
       scale,
       false,
       false);
}

void stop_motion(wuc::Visual const &target) {
    for (wchar_t const *name : {L"Opacity", L"Scale", L"Offset"}) {
        target.StopAnimation(name);
    }
    target.Opacity(1);
    target.Scale({1, 1, 1});
    target.Offset({0, 0, 0});
}

void begin_exit(layout::Element &element) {
    auto *leaving = dynamic_cast<TransitioningElement *>(&element);
    auto *visual = dynamic_cast<Visual *>(&element);
    if (leaving == nullptr || visual == nullptr || !leaving->can_leave || !can_animate(*visual)) {
        return;
    }
    double const duration = leaving->start_exit();
    if (duration <= 0) {
        return;
    }
    leave_later(*visual, duration);
}

void leave_later(Visual const &visual,
                 double duration) {
    // An overlay has no Visual around it, because the window places it.
    ShownChildren &siblings = visual.parent() != nullptr ? visual.parent()->shown_children() : visual.window()->shown_children();
    wuc::Visual const shown = visual.visual();
    siblings.leave(shown);
    run_after(duration, [shown, of = siblings.weak()] {
        if (auto const list = of.lock()) {
            (*list)->remove_leaving(shown);
        }
    });
}

Chain operator|(Chain chain,
                Transition transition) {
    return std::move(chain) | AsymmetricTransition{transition, transition};
}
Chain operator|(Chain chain,
                AsymmetricTransition transition) {
    return Chain{std::make_shared<TransitionNode>(std::move(chain).release(), transition)};
}

} // namespace composi::ui

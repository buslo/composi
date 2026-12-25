#include "composi/ui/platform/motion.hpp"

#include "visual.hpp"

#include "composi/layout/node.hpp"

#include <memory>
#include <utility>

namespace composi::ui {
namespace {

class SlideElement : public layout::WrapperElement, public MovingPart {
protected:
    void placed(Motion) override {
        float const from = -pixels(rect().origin.x + rect().size.width);
        float const to = parent() != nullptr ? pixels(parent()->rect().size.width - rect().origin.x) : 0;
        if (from == from_ && to == to_) {
            return; // the animation that runs now continues
        }
        from_ = from;
        to_ = to;
        auto const animation = Graphics::get().compositor().CreateScalarKeyFrameAnimation();
        animation.InsertKeyFrame(0, from);
        animation.InsertKeyFrame(
           1,
           to,
           easing(Curve::EaseInOut));
        set_timing(animation, {.duration = 1.4});
        animation.IterationBehavior(wuc::AnimationIterationBehavior::Forever);
        content().StartAnimation(L"Offset.X", animation);
    }

private:
    float from_ = 0;
    float to_ = 0;
};

struct SlideNode : layout::WrapperNode {
    using WrapperNode::WrapperNode;
    std::unique_ptr<layout::Element> make_element() const override {
        return std::make_unique<SlideElement>();
    }
};

class TurnElement : public layout::WrapperElement, public MovingPart {
public:
    void set(int steps) {
        if (steps == std::exchange(steps_, steps)) {
            return;
        }
        wuc::Compositor const &compositor = Graphics::get().compositor();
        auto const animation = compositor.CreateScalarKeyFrameAnimation();
        animation.InsertKeyFrame(0, 0);
        animation.InsertKeyFrame(
           1,
           360,
           compositor.CreateStepEasingFunction(steps));
        set_timing(animation, {.duration = 1});
        animation.IterationBehavior(wuc::AnimationIterationBehavior::Forever);
        content().StartAnimation(L"RotationAngleInDegrees", animation);
    }

protected:
    void placed(Motion) override {
        content().CenterPoint({
            pixels(rect().size.width / 2),
            pixels(rect().size.height / 2),
            0,
        });
    }

private:
    int steps_ = 0;
};

struct TurnNode : layout::WrapperNode {
    int steps;
    TurnNode(NodePtr content,
             int s)
        : WrapperNode(std::move(content)),
          steps(s) {}
    std::unique_ptr<layout::Element> make_element() const override {
        return std::make_unique<TurnElement>();
    }
    void update(layout::Element &element) const override {
        static_cast<TurnElement &>(element).set(steps);
    }
};

} // namespace

Chain operator|(Chain chain,
                Slide) {
    return Chain{std::make_shared<SlideNode>(std::move(chain).release())};
}
Chain operator|(Chain chain,
                Turn turn) {
    return Chain{std::make_shared<TurnNode>(std::move(chain).release(), turn.steps)};
}

} // namespace composi::ui

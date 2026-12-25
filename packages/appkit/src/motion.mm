#include "composi/ui/platform/motion.hpp"

#include "visual.hpp"

#include "composi/layout/node.hpp"

#include <memory>
#include <numbers>
#include <utility>

namespace composi::ui {
namespace {

NSString *const kAnimation = @"motion";

/// The layer that a motion moves.
class MotionElement : public layout::WrapperElement, public Visual {
public:
    ~MotionElement() override {
        detach(layer_);
    }
    CALayer *layer() const override {
        return layer_;
    }

protected:
    // Core Animation removes the animation of a layer that leaves the window.
    bool is_moving() const {
        return [layer_ animationForKey:kAnimation] != nil;
    }
    void start(CAAnimation *animation) const {
        animation.repeatCount = HUGE_VALF;
        animation.removedOnCompletion = NO;
        [layer_ addAnimation:animation forKey:kAnimation];
    }

private:
    CALayer *layer_ = [CALayer layer];
};

class SlideElement : public MotionElement {
public:
    void placed() override {
        double const from = -NSMaxX(layer().frame);
        double const to = layer().superlayer.bounds.size.width - NSMinX(layer().frame);
        if (from == from_ && to == to_ && is_moving()) {
            return; // the animation that runs now continues
        }
        from_ = from;
        to_ = to;
        CABasicAnimation *animation = [CABasicAnimation animationWithKeyPath:@"transform.translation.x"];
        animation.fromValue = @(from);
        animation.toValue = @(to);
        animation.duration = 1.4;
        animation.timingFunction = [CAMediaTimingFunction functionWithName:kCAMediaTimingFunctionEaseInEaseOut];
        start(animation);
    }

private:
    double from_ = 0;
    double to_ = 0;
};

struct SlideNode : layout::WrapperNode {
    using WrapperNode::WrapperNode;
    std::unique_ptr<layout::Element> make_element() const override {
        return std::make_unique<SlideElement>();
    }
};

class TurnElement : public MotionElement {
public:
    int steps = 1;

    void placed() override {
        if (is_moving()) {
            return;
        }
        NSMutableArray<NSNumber *> *angles = [NSMutableArray array];
        for (int i = 0; i < steps; ++i) {
            [angles addObject:@(2 * std::numbers::pi * i / steps)]; // the y axis goes down, so this is clockwise
        }
        CAKeyframeAnimation *animation = [CAKeyframeAnimation animationWithKeyPath:@"transform.rotation.z"];
        animation.values = angles;
        animation.calculationMode = kCAAnimationDiscrete;
        animation.duration = 1;
        start(animation);
    }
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
        static_cast<TurnElement &>(element).steps = steps;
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

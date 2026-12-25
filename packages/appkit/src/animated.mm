#include "animated.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <utility>

namespace composi::ui {
namespace {

CAMediaTimingFunctionName native(Curve curve) {
    switch (curve) {
    case Curve::EaseInOut:
        return kCAMediaTimingFunctionEaseInEaseOut;
    case Curve::EaseOut:
        return kCAMediaTimingFunctionEaseOut;
    case Curve::Linear:
        return kCAMediaTimingFunctionLinear;
    }
    return kCAMediaTimingFunctionEaseInEaseOut;
}

} // namespace

void set_timing(CAAnimation *animation,
                CALayer *layer,
                AnimationOptions const &options) {
    animation.duration = options.duration;
    animation.timingFunction = [CAMediaTimingFunction functionWithName:native(options.curve)];
    if (options.delay > 0) {
        animation.beginTime = [layer convertTime:CACurrentMediaTime() fromLayer:nil] + options.delay;
        animation.fillMode = kCAFillModeBackwards; // the old look until the start
    }
}

namespace {

CGRect frame_of(Visual const &visual) {
    return visual.view() != nil ? visual.view().frame : visual.layer().frame;
}

/// The opacity of a view. A layer without a view has none that can change here.
double opacity_of(Visual const &visual) {
    return visual.view() != nil ? visual.view().alphaValue : 1;
}

id path_of(CALayer *layer) {
    return [layer isKindOfClass:CAShapeLayer.class] ? (__bridge id) static_cast<CAShapeLayer *>(layer).path : nil;
}

NSArray<NSString *> *color_keys(CALayer *layer) {
    return [layer isKindOfClass:CAShapeLayer.class] ? @[ @"backgroundColor", @"borderColor", @"fillColor", @"strokeColor" ] : @[];
}

std::size_t step_count(id path) {
    __block std::size_t count = 0;
    CGPathApplyWithBlock((__bridge CGPathRef) path, ^(CGPathElement const *) {
        ++count;
    });
    return count;
}

/// The smallest distance between the starts, the centers, and the ends of two ranges.
/// A text in the center thus stays there when it gets another length, and a text at the start does too.
double aligned_distance(double old_start,
                        double old_length,
                        double start,
                        double length) {
    double const at_start = old_start - start;
    double const at_end = at_start + old_length - length;
    return std::ranges::min(
       {
           at_start,
           (at_start + at_end) / 2,
           at_end,
       },
       {},
       [](double value) {
           return std::abs(value);
       });
}

} // namespace

void AnimatedElement::set(Animated const &animated) {
    changed_ = changed_ || (animated_ && !(animated_->key == animated.key));
    animated_ = animated;
}

std::optional<AnimationOptions> AnimatedElement::take() {
    if (!std::exchange(changed_, false) || NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion) {
        return std::nullopt;
    }
    return animated_->options;
}

OldLook::OldLook(Visual const &visual)
    : layer_(visual.layer()),
      was_visible_(visual.view() != nil ? visual.view().superview != nil : layer_.superlayer != nil),
      frame_(frame_of(visual)),
      opacity_(opacity_of(visual)),
      corner_radius_(layer_.cornerRadius),
      border_width_(layer_.borderWidth),
      path_(path_of(layer_)) {
    NSMutableDictionary<NSString *, id> *colors = [NSMutableDictionary dictionary];
    CALayer *shown = layer_.animationKeys.count > 0 && layer_.presentationLayer != nil ? layer_.presentationLayer : layer_;
    for (NSString *key in color_keys(layer_)) {
        colors[key] = [shown valueForKey:key];
    }
    colors_ = colors;
    for (CALayer *part in visual.parts()) {
        parts_.emplace_back(part, part.frame.origin);
    }
}

void OldLook::animate(Visual const &visual,
                      AnimationOptions const &options) const {
    CALayer *layer = visual.layer();
    if (!was_visible_ || layer != layer_ || options.duration <= 0) {
        return;
    }
    auto const start_on = [&](CALayer *target,
                              NSString *key_path,
                              id from,
                              id to,
                              bool adds) {
        CABasicAnimation *animation = [CABasicAnimation animationWithKeyPath:key_path];
        animation.fromValue = from;
        animation.toValue = to;
        animation.additive = adds;
        set_timing(
           animation,
           target,
           options);
        // The ones that add run together, so each one needs its own key.
        static std::size_t count = 0;
        [target addAnimation:animation forKey:adds ? [NSString stringWithFormat:@"%@ %zu", key_path, ++count] : key_path];
    };
    auto const start = [&](NSString *key_path,
                           id from,
                           id to,
                           bool adds) {
        start_on(
           layer,
           key_path,
           from,
           to,
           adds);
    };
    auto const add = [&](NSString *key_path, double distance) {
        if (distance != 0) {
            start(
               key_path,
               @(distance),
               @0,
               true);
        }
    };

    for (auto const &[part, origin] : parts_) {
        double const distance = origin.y - part.frame.origin.y;
        if (part.superlayer != nil && distance != 0) {
            start_on(
               part,
               @"position.y",
               @(distance),
               @0,
               true);
        }
    }

    CGRect const frame = frame_of(visual);
    if (visual.keeps_alignment()) {
        if (!CGRectIsEmpty(frame_)) { // an empty text was not visible
            add(
               @"position.x",
               aligned_distance(
                  frame_.origin.x,
                  frame_.size.width,
                  frame.origin.x,
                  frame.size.width));
            add(
               @"position.y",
               aligned_distance(
                  frame_.origin.y,
                  frame_.size.height,
                  frame.origin.y,
                  frame.size.height));
        }
        return;
    }
    double const width = visual.can_resize() ? frame_.size.width - frame.size.width : 0;
    double const height = visual.can_resize() ? frame_.size.height - frame.size.height : 0;
    // The position is the place of the anchor point, so a new size moves it too.
    add(@"position.x", frame_.origin.x - frame.origin.x + layer.anchorPoint.x * width);
    add(@"position.y", frame_.origin.y - frame.origin.y + layer.anchorPoint.y * height);
    add(@"bounds.size.width", width);
    add(@"bounds.size.height", height);
    add(@"opacity", opacity_ - opacity_of(visual));
    if (!visual.can_resize()) {
        return;
    }
    add(@"cornerRadius", corner_radius_ - layer.cornerRadius);
    add(@"borderWidth", border_width_ - layer.borderWidth);
    id const path = path_of(layer);
    // Core Animation can only move the points of a path, and not add one.
    if (path_ != nil && path != nil && !CGPathEqualToPath((__bridge CGPathRef) path_, (__bridge CGPathRef) path) && step_count(path_) == step_count(path)) {
        start(
           @"path",
           path_,
           path,
           false);
    }
    for (NSString *key in color_keys(layer)) {
        id const from = colors_[key];
        id const to = [layer valueForKey:key];
        if (from != nil && to != nil && !CGColorEqualToColor((__bridge CGColorRef) from, (__bridge CGColorRef) to)) {
            start(
               key,
               from,
               to,
               false);
        }
    }
}

namespace {

struct AnimatedNode : layout::WrapperNode {
    Animated animated;
    AnimatedNode(NodePtr node,
                 Animated a)
        : WrapperNode(std::move(node)),
          animated(std::move(a)) {}
    std::unique_ptr<layout::Element> make_element() const override {
        return std::make_unique<AnimatedElement>();
    }
    void update(layout::Element &element) const override {
        static_cast<AnimatedElement &>(element).set(animated);
    }
};

} // namespace

Chain operator|(Chain chain,
                Animated animated) {
    return Chain{std::make_shared<AnimatedNode>(std::move(chain).release(), std::move(animated))};
}

} // namespace composi::ui

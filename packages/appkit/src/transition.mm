#include "transition.hpp"

#include "animated.hpp"

#include "composi/layout/node.hpp"

#include <cstdint>
#include <memory>
#include <utility>

@implementation ComposiTransitionView

- (NSView *)hitTest:(NSPoint)point {
    return composi::ui::is_leaving(self) ? nil : [super hitTest:point];
}

@end

namespace composi::ui {
namespace {

NSString *const kOpacity = @"transition opacity";
NSString *const kTransform = @"transition transform";

NSHashTable<NSView *> *leaving_views() {
    static NSHashTable<NSView *> *const views = [NSHashTable weakObjectsHashTable];
    return views;
}

/// The one between begin_exit() and finish_exit().
struct Exit {
    NSView *view = nil;
    double duration = 0;
};
Exit current_exit;

/// The scale has its center in the center of the view, and a transform starts at the anchor point.
CATransform3D transform_of(CALayer *layer,
                           Transition const &transition) {
    double const x = layer.bounds.size.width * (0.5 - layer.anchorPoint.x);
    double const y = layer.bounds.size.height * (0.5 - layer.anchorPoint.y);
    CATransform3D const moved = CATransform3DMakeTranslation(
       transition.offset.x + transition.offset_fraction.x * layer.bounds.size.width + x,
       transition.offset.y + transition.offset_fraction.y * layer.bounds.size.height + y,
       0);
    return CATransform3DTranslate(
       CATransform3DScale(
          moved,
          transition.scale,
          transition.scale,
          1),
       -x,
       -y,
       0);
}

void start(CALayer *layer,
           NSString *name,
           NSString *key_path,
           id from,
           id to,
           AnimationOptions const &options,
           bool stays) {
    CABasicAnimation *animation = [CABasicAnimation animationWithKeyPath:key_path];
    animation.fromValue = from;
    animation.toValue = to;
    set_timing(
       animation,
       layer,
       options);
    if (stays) { // until the view is gone
        animation.fillMode = kCAFillModeBoth;
        animation.removedOnCompletion = NO;
    }
    [layer addAnimation:animation forKey:name];
}

class TransitionElement : public layout::WrapperElement, public Visual, public TransitioningElement {
public:
    AsymmetricTransition transition;

    ~TransitionElement() override {
        detach(view_);
    }
    NSView *view() const override {
        return view_;
    }
    CALayer *layer() const override {
        return view_.layer;
    }
    NSView *transition_view() const override {
        return view_;
    }

    void animate_in_once() override {
        if (std::exchange(is_inserted, false) && can_animate(view_)) {
            animate_in(view_, transition.enter);
        }
    }
    double start_exit() override {
        AnimationOptions const &options = transition.exit.animation;
        if (options.duration <= 0) {
            return 0;
        }
        animate_out(view_, transition.exit);
        return options.delay + options.duration;
    }

private:
    ComposiTransitionView *view_ = [[ComposiTransitionView alloc] initWithFrame:NSZeroRect];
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

} // namespace

bool can_animate(NSView *view) {
    return view.window.visible && !NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion;
}

void animate_in(NSView *view,
                Transition const &transition,
                bool from_shown) {
    if (transition.animation.duration <= 0) {
        return; // Core Animation reads 0 as its default duration
    }
    CALayer *layer = view.layer;
    CALayer *shown = from_shown ? layer.presentationLayer : nil;
    id const opacity = shown != nil ? @(shown.opacity) : @(transition.opacity);
    id const transform = shown != nil ? @(shown.transform) : @(transform_of(layer, transition));
    start(
       layer,
       kOpacity,
       @"opacity",
       opacity,
       @(view.alphaValue),
       transition.animation,
       false);
    start(
       layer,
       kTransform,
       @"transform",
       transform,
       @(CATransform3DIdentity),
       transition.animation,
       false);
}

void animate_out(NSView *view,
                 Transition const &transition) {
    CALayer *layer = view.layer;
    // The way in can still run, and the way out then starts from what the user sees.
    CALayer *shown = layer.animationKeys.count > 0 && layer.presentationLayer != nil ? layer.presentationLayer : layer;
    id const opacity = @(shown.opacity);
    id const transform = @(shown.transform);
    start(
       layer,
       kOpacity,
       @"opacity",
       opacity,
       @(transition.opacity),
       transition.animation,
       true);
    start(
       layer,
       kTransform,
       @"transform",
       transform,
       @(transform_of(layer, transition)),
       transition.animation,
       true);
}

namespace {

/// AppKit does this only for a view that leaves the window.
void take_focus(NSView *view) {
    NSResponder *focused = view.window.firstResponder;
    if ([focused isKindOfClass:NSView.class] && [static_cast<NSView *>(focused) isDescendantOf:view]) {
        [view.window makeFirstResponder:nil];
    }
}

void remove_animations(NSView *view) {
    [view.layer removeAnimationForKey:kOpacity];
    [view.layer removeAnimationForKey:kTransform];
}

void remove_later(NSView *view,
                  double duration) {
    dispatch_after(
       dispatch_time(DISPATCH_TIME_NOW, static_cast<std::int64_t>(duration * NSEC_PER_SEC)),
       dispatch_get_main_queue(),
       ^{
           if (is_leaving(view)) { // a hidden element can be back
               [view removeFromSuperview];
               [leaving_views() removeObject:view];
               remove_animations(view);
           }
       });
}

} // namespace

bool begin_hide(NSView *view,
                Transition const &transition) {
    if (transition.animation.duration <= 0 || !can_animate(view)) {
        return false;
    }
    animate_out(view, transition);
    [leaving_views() addObject:view];
    take_focus(view);
    remove_later(view, transition.animation.delay + transition.animation.duration);
    return true;
}

bool stop_hide(NSView *view) {
    bool const was_leaving = is_leaving(view);
    [leaving_views() removeObject:view];
    return was_leaving;
}

void animate_back(NSView *view,
                  Transition const &transition,
                  bool was_leaving) {
    if (transition.animation.duration > 0 && can_animate(view)) {
        animate_in(
           view,
           transition,
           was_leaving);
    } else {
        remove_animations(view);
    }
}

bool is_in_use(NSView *view) {
    if (view.window == nil) {
        return false;
    }
    for (NSView *outer = view; outer != nil; outer = outer.superview) {
        if (is_leaving(outer)) {
            return false;
        }
    }
    return true;
}

bool begin_exit(layout::Element &element) {
    auto *leaving = dynamic_cast<TransitioningElement *>(&element);
    if (leaving == nullptr || !leaving->can_leave || !can_animate(leaving->transition_view())) {
        return false;
    }
    double const duration = leaving->start_exit();
    if (duration <= 0) {
        return false;
    }
    current_exit = {leaving->transition_view(), duration};
    [leaving_views() addObject:current_exit.view];
    keeps_views = true;
    return true;
}

void finish_exit() {
    keeps_views = false;
    Exit const done = std::exchange(current_exit, {});
    take_focus(done.view);
    remove_later(done.view, done.duration);
}

bool is_leaving(NSView *view) {
    return [leaving_views() containsObject:view];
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

#include "animated.hpp"

#include "graphics.hpp"

#include <memory>
#include <optional>
#include <utility>

namespace composi::ui {

void AnimatedElement::set(Animated const &animated) {
    changed_ = changed_ || (animated_ && !(animated_->key == animated.key));
    animated_ = animated;
}

std::optional<AnimationOptions> AnimatedElement::take() {
    if (!std::exchange(changed_, false) || !motion_is_on()) {
        return std::nullopt;
    }
    return animated_->options;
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

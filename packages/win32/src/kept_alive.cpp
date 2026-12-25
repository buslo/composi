#include "composi/ui/kept_alive.hpp"

#include "kept_alive.hpp"
#include "transition.hpp"

#include <memory>
#include <utility>

namespace composi::ui {
namespace {

struct KeptAliveNode : layout::WrapperNode {
    KeptAlive kept;
    KeptAliveNode(NodePtr node,
                  KeptAlive k)
        : WrapperNode(std::move(node)),
          kept(k) {}
    std::unique_ptr<layout::Element> make_element() const override {
        return std::make_unique<KeptAlivePart>();
    }
    void update(layout::Element &element) const override {
        auto &part = static_cast<KeptAlivePart &>(element);
        part.transition = kept.transition;
        part.set(kept.hidden);
    }
};

} // namespace

void KeptAlivePart::start_hide() {
    if (!transition || transition->exit.animation.duration <= 0 || !can_animate(*this)) {
        return;
    }
    AnimationOptions const &options = transition->exit.animation;
    animate_out(
       content(),
       transition->exit,
       size(),
       scale());
    leave_later(*this, options.delay + options.duration);
}

void KeptAlivePart::come_back(bool was_leaving) {
    if (!transition) {
        return;
    }
    bool const moves = transition->enter.animation.duration > 0 && can_animate(*this);
    if (!moves || !was_leaving) {
        stop_motion(content());
    }
    if (moves) {
        animate_in(
           content(),
           transition->enter,
           size(),
           scale(),
           was_leaving);
    }
}

Chain operator|(Chain chain,
                KeptAlive kept) {
    return Chain{std::make_shared<KeptAliveNode>(std::move(chain).release(), kept)};
}

} // namespace composi::ui

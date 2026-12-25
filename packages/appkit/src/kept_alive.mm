#include "composi/ui/kept_alive.hpp"

#include "focus.hpp"
#include "kept_alive.hpp"
#include "presentation.hpp"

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
        return std::make_unique<KeptAliveView>();
    }
    void update(layout::Element &element) const override {
        auto &view = static_cast<KeptAliveView &>(element);
        view.transition = kept.transition;
        view.set(kept.hidden);
    }
};

} // namespace

void KeptAliveView::hide() {
    focus_ = FocusElement::is_in(view_) ? static_cast<NSView *>(FocusElement::focused_view(view_.window)) : nil;
    if (transition) {
        begin_hide(view_, transition->exit);
    }
}

void KeptAliveView::come_back() {
    if (transition) {
        animate_back(
           view_,
           transition->enter,
           std::exchange(was_leaving_, false));
    }
    if (NSView *view = focus_) {
        OverlayElement::give_back_focus(view);
    }
    focus_ = nil;
}

Chain operator|(Chain chain,
                KeptAlive kept) {
    return Chain{std::make_shared<KeptAliveNode>(std::move(chain).release(), kept)};
}

} // namespace composi::ui

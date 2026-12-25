#include "composi/ui/kept_alive.hpp"

#include "composi/layout/node.hpp"

#include <memory>
#include <utility>

namespace composi::ui {
namespace {

/// It needs no Visual, because the Placer takes each visual that it does not place out of the window.
struct KeptAliveNode : layout::WrapperNode {
    bool hidden;
    KeptAliveNode(NodePtr node, bool h) : WrapperNode(std::move(node)), hidden(h) {}
    std::unique_ptr<layout::Element> make_element() const override { return std::make_unique<layout::KeptAliveElement>(); }
    void update(layout::Element &element) const override { static_cast<layout::KeptAliveElement &>(element).set(hidden); }
};

} // namespace

Chain operator|(Chain chain, KeptAlive kept) { return Chain{std::make_shared<KeptAliveNode>(std::move(chain).release(), kept.hidden)}; }

} // namespace composi::ui

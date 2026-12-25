#include "composi/ui/kept_alive.hpp"

#include "pass_view.hpp"
#include "visual.hpp"

#include "composi/layout/node.hpp"

#include <memory>
#include <utility>

namespace composi::ui {
namespace {

/// It has a view, so that the Placer can take the layers of the content out of the window too.
class KeptAliveView : public layout::KeptAliveElement, public Visual {
public:
    ~KeptAliveView() override { detach(view_); }
    NSView *view() const override { return view_; }
    CALayer *layer() const override { return view_.layer; }

private:
    ComposiPassView *view_ = [[ComposiPassView alloc] initWithFrame:NSZeroRect];
};

struct KeptAliveNode : layout::WrapperNode {
    bool hidden;
    KeptAliveNode(NodePtr node, bool h) : WrapperNode(std::move(node)), hidden(h) {}
    std::unique_ptr<layout::Element> make_element() const override { return std::make_unique<KeptAliveView>(); }
    void update(layout::Element &element) const override { static_cast<KeptAliveView &>(element).set(hidden); }
};

} // namespace

Chain operator|(Chain chain, KeptAlive kept) { return Chain{std::make_shared<KeptAliveNode>(std::move(chain).release(), kept.hidden)}; }

} // namespace composi::ui

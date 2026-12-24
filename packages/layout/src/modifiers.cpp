#include "compose/layout/modifiers.hpp"

#include "compose/layout/containers.hpp"
#include "compose/layout/element.hpp"
#include "compose/layout/node.hpp"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <utility>

namespace compose::layout {
namespace {

/// A node around one other node. It takes the key of that node, because the reconciler reads the outermost key.
struct WrapperNode : LayoutNode {
  NodePtr wrapped;
  explicit WrapperNode(NodePtr node) : wrapped(std::move(node)) { key = wrapped->key; }
  NodeList build_content() const override { return {wrapped}; }
};

class PaddingElement : public Element {
public:
  Padding padding{0};

protected:
  Size pick_size(Proposal proposal) override {
    Size const size = children()[0]->measure(inside(proposal));
    return {size.width + padding.left + padding.right, size.height + padding.top + padding.bottom};
  }
  void place_children(Proposal proposal, Size) override { children()[0]->place({padding.left, padding.top}, inside(proposal)); }

private:
  static std::optional<double> less(std::optional<double> space, double used) {
    return space.transform([=](double value) { return std::max(0.0, value - used); });
  }
  Proposal inside(Proposal proposal) const {
    return {less(proposal.width, padding.left + padding.right), less(proposal.height, padding.top + padding.bottom)};
  }
};

struct PaddingNode : WrapperNode {
  Padding padding;
  PaddingNode(NodePtr node, Padding p) : WrapperNode(std::move(node)), padding(p) {}
  std::unique_ptr<Element> make_element() const override { return std::make_unique<PaddingElement>(); }
  void update(Element &element) const override { static_cast<PaddingElement &>(element).padding = padding; }
};

class FrameElement : public Element {
public:
  Frame options;

protected:
  Size pick_size(Proposal proposal) override {
    Proposal const space = inside(proposal);
    Size const content = children()[0]->measure(space);
    return {options.width ? space.width.value_or(content.width) : content.width, options.height ? space.height.value_or(content.height) : content.height};
  }
  void place_children(Proposal proposal, Size size) override {
    Proposal const space = inside(proposal);
    children()[0]->place(options.align.place(size, children()[0]->measure(space)), space);
  }

private:
  static std::optional<double> choose(std::optional<double> fixed, std::optional<double> offered) {
    return fixed.has_value() && *fixed != kInfinity ? fixed : offered;
  }
  Proposal inside(Proposal proposal) const { return {choose(options.width, proposal.width), choose(options.height, proposal.height)}; }
};

struct FrameNode : WrapperNode {
  Frame options;
  FrameNode(NodePtr node, Frame o) : WrapperNode(std::move(node)), options(o) {}
  std::unique_ptr<Element> make_element() const override { return std::make_unique<FrameElement>(); }
  void update(Element &element) const override { static_cast<FrameElement &>(element).options = options; }
};

/// The element of Background and Overlay. One child is the content, and the other one is a Box with the decoration.
class DecorationElement : public Element {
public:
  explicit DecorationElement(std::size_t content) : content_(content) {}

  Alignment align;

protected:
  Size pick_size(Proposal proposal) override { return children()[content_]->measure(proposal); }
  void place_children(Proposal proposal, Size size) override {
    Element &decoration = *children()[1 - content_];
    children()[content_]->place({}, proposal);
    decoration.place(align.place(size, decoration.measure(size)), size);
  }

private:
  std::size_t content_; // the index of the content among the children
};

template <bool in_front>
struct DecorationNode : WrapperNode {
  Alignment align;
  NodePtr decoration; // always one node, so that the element can find the content by its index

  DecorationNode(NodePtr node, Alignment a, NodeBuilder c) : WrapperNode(std::move(node)), align(a), decoration(Box(a, std::move(c)).release()) {}

  NodeList build_content() const override {
    if (in_front) {
      return {wrapped, decoration};
    }
    return {decoration, wrapped};
  }
  std::unique_ptr<Element> make_element() const override { return std::make_unique<DecorationElement>(in_front ? 0 : 1); }
  void update(Element &element) const override { static_cast<DecorationElement &>(element).align = align; }
};

} // namespace

Chain operator|(Chain chain, Padding padding) { return Chain{std::make_shared<PaddingNode>(std::move(chain).release(), padding)}; }
Chain operator|(Chain chain, Frame frame) { return Chain{std::make_shared<FrameNode>(std::move(chain).release(), frame)}; }
Chain operator|(Chain chain, Background background) {
  return Chain{std::make_shared<DecorationNode<false>>(std::move(chain).release(), background.align, std::move(background.content))};
}
Chain operator|(Chain chain, Overlay overlay) {
  return Chain{std::make_shared<DecorationNode<true>>(std::move(chain).release(), overlay.align, std::move(overlay.content))};
}

} // namespace compose::layout

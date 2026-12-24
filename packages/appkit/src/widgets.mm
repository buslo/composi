#include "compose/appkit/widgets.hpp"

#include "click.hpp"
#include "text.hpp"
#include "visual.hpp"

#include "compose/composition/component.hpp"
#include "compose/composition/local.hpp"
#include "compose/layout/node.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace compose::appkit {
namespace {

Local<double> font_size{13};
Local<Weight> font_weight{Weight::Regular};
Local<std::optional<Color>> text_color{std::nullopt};

void set_color(Color const &color, void (^set)(CGColorRef)) {
  CGColorRef const native = CGColorCreateSRGB(color.red, color.green, color.blue, color.alpha);
  set(native);
  CGColorRelease(native);
}

class RectangleElement : public Element, public Visual {
public:
  ~RectangleElement() override { [layer_ removeFromSuperlayer]; }

  void set(Shape const &shape) {
    CALayer *layer = layer_;
    set_color(shape.fill, ^(CGColorRef color) { layer.backgroundColor = color; });
    set_color(shape.border, ^(CGColorRef color) { layer.borderColor = color; });
    layer.cornerRadius = shape.radius;
    layer.borderWidth = shape.border_width;
  }
  CALayer *layer() const override { return layer_; }

protected:
  Size pick_size(Proposal proposal) override { return {proposal.width.value_or(10), proposal.height.value_or(10)}; }

private:
  CALayer *layer_ = [CALayer layer];
};

struct RectangleNode : LayoutNode {
  Shape shape;
  explicit RectangleNode(Shape s) : shape(s) {}
  std::unique_ptr<Element> make_element() const override { return std::make_unique<RectangleElement>(); }
  void update(Element &element) const override { static_cast<RectangleElement &>(element).set(shape); }
};

struct TextNode : LayoutNode {
  std::string text;
  explicit TextNode(std::string t) : text(std::move(t)) {}
  std::unique_ptr<Element> make_element() const override { return std::make_unique<TextElement>(); }

  /// Reads the style here and not in Text(), because a Font on the right of the Text comes after that call.
  void update(Element &element) const override {
    static_cast<TextElement &>(element).set(text, {font_size.current(), font_weight.current(), text_color.current()});
  }
};

struct ClickNode : WrapperNode {
  std::function<void()> action;
  ClickNode(NodePtr node, std::function<void()> a) : WrapperNode(std::move(node)), action(std::move(a)) {}
  std::unique_ptr<Element> make_element() const override { return std::make_unique<ClickElement>(); }
  void update(Element &element) const override { static_cast<ClickElement &>(element).action = action; }
};

} // namespace

Chain Rectangle(Shape shape) { return Chain{std::make_shared<RectangleNode>(shape)}; }
Chain Text(std::string text) { return Chain{std::make_shared<TextNode>(std::move(text))}; }

Chain Button(std::string label, std::function<void()> on_click) {
  // This gray is visible on a light and on a dark window.
  return Text(std::move(label)) | Padding{12, 5} | Background{[] { Rectangle({.fill = {0.5, 0.5, 0.5, 0.25}, .radius = 6}); }} | OnClick{std::move(on_click)};
}

Chain operator|(Chain chain, Font font) {
  std::vector<LocalValue> values;
  if (font.size) {
    values.push_back(font_size.with(*font.size));
  }
  if (font.weight) {
    values.push_back(font_weight.with(*font.weight));
  }
  return wrap_locals(std::move(chain), std::move(values));
}

Chain operator|(Chain chain, TextColor color) { return wrap_locals(std::move(chain), {text_color.with(color.color)}); }

Chain operator|(Chain chain, OnClick on_click) {
  return Chain{std::make_shared<ClickNode>(std::move(chain).release(), std::move(on_click.action))};
}

} // namespace compose::appkit

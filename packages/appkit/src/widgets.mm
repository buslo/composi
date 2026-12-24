#include "compose/appkit/widgets.hpp"

#include "click.hpp"
#include "clip.hpp"
#include "fill.hpp"
#include "image.hpp"
#include "scroll.hpp"
#include "text.hpp"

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

struct FillNode : LayoutNode {
    Shape shape;
    Color color;
    std::optional<Border> border;
    FillNode(Shape s, Color c, std::optional<Border> b) : shape(std::move(s)), color(c), border(b) {}
    std::unique_ptr<Element> make_element() const override { return std::make_unique<FillElement>(); }
    void update(Element &element) const override { static_cast<FillElement &>(element).set(shape, color, border); }
};

struct ImageNode : LayoutNode {
    std::string file;
    Fit fit;
    ImageNode(std::string f, Fit how) : file(std::move(f)), fit(how) {}
    std::unique_ptr<Element> make_element() const override { return std::make_unique<ImageElement>(); }
    void update(Element &element) const override { static_cast<ImageElement &>(element).set(file, fit); }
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

struct ScrollNode : WrapperNode {
    ScrollOptions options;
    ScrollNode(NodePtr node, ScrollOptions o) : WrapperNode(std::move(node)), options(o) {}
    std::unique_ptr<Element> make_element() const override { return std::make_unique<ScrollElement>(); }
    void update(Element &element) const override { static_cast<ScrollElement &>(element).start = options.start; }
};

struct ClipNode : WrapperNode {
    Shape shape;
    ClipNode(NodePtr node, Shape s) : WrapperNode(std::move(node)), shape(std::move(s)) {}
    std::unique_ptr<Element> make_element() const override { return std::make_unique<ClipElement>(); }
    void update(Element &element) const override { static_cast<ClipElement &>(element).shape = shape; }
};

} // namespace

Chain Fill(Shape shape, Color color, std::optional<Border> border) { return Chain{std::make_shared<FillNode>(std::move(shape), color, border)}; }
Chain Scroll(NodeBuilder content) { return Scroll({}, std::move(content)); }
Chain Scroll(ScrollOptions options, NodeBuilder content) {
    Chain column = Column(std::move(content)) | Frame{.width = kInfinity};
    return Chain{std::make_shared<ScrollNode>(std::move(column).release(), options)};
}
Chain Image(std::string file, Fit fit) { return Chain{std::make_shared<ImageNode>(std::move(file), fit)}; }
Chain Text(std::string text) { return Chain{std::make_shared<TextNode>(std::move(text))}; }

Chain Button(std::string label, std::function<void()> on_click) {
    // This gray is visible on a light and on a dark window.
    return Text(std::move(label)) | Padding{12, 5} | Background{[] { Fill(RoundedRectangle{6}, {0.5, 0.5, 0.5, 0.25}); }} | OnClick{std::move(on_click)};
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

Chain operator|(Chain chain, Clip clip) { return Chain{std::make_shared<ClipNode>(std::move(chain).release(), std::move(clip.shape))}; }

} // namespace compose::appkit

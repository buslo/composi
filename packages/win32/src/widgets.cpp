#include "composi/ui/widgets.hpp"

#include "accessibility.hpp"
#include "click.hpp"
#include "clip.hpp"
#include "composi/ui/platform/locals.hpp"
#include "composi/ui/platform/look.hpp"
#include "drag_box.hpp"
#include "fill.hpp"
#include "focus.hpp"
#include "hover.hpp"
#include "image.hpp"
#include "safe_area.hpp"
#include "scroll.hpp"
#include "text.hpp"
#include "text_input.hpp"

#include "composi/composition/component.hpp"
#include "composi/composition/local.hpp"
#include "composi/layout/node.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace composi::ui {
namespace {

Local<Weight> font_weight{Weight::Regular};
Local<int> max_lines{kUnlimited};

/// Reads a key here, at the element, so that a theme inside a Foreground sets the color too.
std::optional<Color> current_color() {
    std::optional<ColorStyle> const &style = foreground.current();
    return style ? std::optional(style->current()) : std::nullopt;
}

/// The style that the modifiers around the current node set. Read it in update(), because a modifier on the right comes after the call.
TextStyle current_text_style() {
    return {
        font_size.current(),
        font_weight.current(),
        current_color(),
    };
}

} // namespace

namespace {

struct FillNode : LayoutNode {
    Shape shape;
    PaintStyle style;
    std::optional<Border> border;
    FillNode(Shape s,
             PaintStyle p,
             std::optional<Border> b)
        : shape(std::move(s)),
          style(p),
          border(b) {}
    std::unique_ptr<Element> make_element() const override {
        return std::make_unique<FillElement>();
    }
    void update(Element &element) const override {
        std::optional<Line> const line = border ? std::optional(Line{border->color.current(), border->width}) : std::nullopt;
        static_cast<FillElement &>(element).set(
           shape,
           style.current(),
           line);
    }
};

struct ImageNode : LayoutNode {
    std::string file;
    Fit fit;
    ImageNode(std::string f,
              Fit how)
        : file(std::move(f)),
          fit(how) {}
    std::unique_ptr<Element> make_element() const override {
        return std::make_unique<ImageElement>();
    }
    void update(Element &element) const override {
        auto &image = static_cast<ImageElement &>(element);
        image.label = accessibility_label.current();
        image.set(
           file,
           fit,
           current_color());
    }
};

struct TextNode : LayoutNode {
    std::string text;
    explicit TextNode(std::string t)
        : text(std::move(t)) {}
    std::unique_ptr<Element> make_element() const override {
        return std::make_unique<TextElement>();
    }
    void update(Element &element) const override {
        auto &label = static_cast<TextElement &>(element);
        label.label = accessibility_label.current();
        label.set(
           text,
           current_text_style(),
           max_lines.current());
    }
};

/// The label and the hint of the current node. Call it in update().
void name_text_box(TextBoxElement &box) {
    box.label = accessibility_label.current().empty() ? control_label.current() : accessibility_label.current();
    box.hint = accessibility_hint.current();
}

struct SelectableTextNode : LayoutNode {
    std::string text;
    explicit SelectableTextNode(std::string t)
        : text(std::move(t)) {}
    std::unique_ptr<Element> make_element() const override {
        return std::make_unique<SelectableTextElement>();
    }
    void update(Element &element) const override {
        auto &label = static_cast<SelectableTextElement &>(element);
        label.set(text, current_text_style());
        name_text_box(label);
    }
};

template <bool secure>
struct TextFieldNode : LayoutNode {
    State<std::string> state;
    std::string text; // the committed value
    TextFieldOptions options;
    TextFieldNode(State<std::string> s,
                  TextFieldOptions o)
        : state(std::move(s)),
          text(*state),
          options(std::move(o)) {}
    std::unique_ptr<Element> make_element() const override {
        return std::make_unique<TextFieldElement>(secure);
    }
    void update(Element &element) const override {
        auto &field = static_cast<TextFieldElement &>(element);
        field.set_style(
           options.placeholder,
           current_text_style(),
           align_right.current());
        name_text_box(field);
        field.set_enabled(!is_disabled.current());
        field.set(
           state,
           text,
           options.on_submit);
    }
};

struct TextEditorNode : LayoutNode {
    State<std::string> state;
    std::string text; // the committed value
    TextEditorOptions options;
    TextEditorNode(State<std::string> s,
                   TextEditorOptions o)
        : state(std::move(s)),
          text(*state),
          options(std::move(o)) {}
    std::unique_ptr<Element> make_element() const override {
        return std::make_unique<TextEditorElement>();
    }
    void update(Element &element) const override {
        auto &editor = static_cast<TextEditorElement &>(element);
        editor.max_lines = options.max_lines;
        editor.set_style(
           options.placeholder,
           current_text_style(),
           align_right.current());
        name_text_box(editor);
        editor.set_enabled(!is_disabled.current());
        editor.set(
           state,
           text,
           options.on_submit);
    }
};

/// Makes the node inside its own component, so that a change of the text does not run the caller again.
template <class InputNode>
Chain input(auto state,
            auto options) {
    return Chain{std::make_shared<ComponentNode>(
       [state, options] {
           BuildContext::emit(std::make_shared<InputNode>(state, options));
       },
       0)};
}

struct ClickNode : WrapperNode {
    std::function<void()> action;
    std::function<void(bool)> report;
    ClickNode(NodePtr node,
              std::function<void()> a,
              std::function<void(bool)> r)
        : WrapperNode(std::move(node)),
          action(std::move(a)),
          report(std::move(r)) {}
    std::unique_ptr<Element> make_element() const override {
        return std::make_unique<ClickElement>();
    }
    void update(Element &element) const override {
        auto &click = static_cast<ClickElement &>(element);
        click.label = accessibility_label.current();
        click.title = control_label.current();
        click.hint = accessibility_hint.current();
        click.set(
           action,
           !is_disabled.current(),
           report);
    }
};

struct DragBoxNode : WrapperNode {
    using WrapperNode::WrapperNode;
    std::unique_ptr<Element> make_element() const override {
        return std::make_unique<DragBoxElement>();
    }
};

struct ScrollNode : WrapperNode {
    ScrollOptions options;
    ScrollNode(NodePtr node,
               ScrollOptions o)
        : WrapperNode(std::move(node)),
          options(o) {}
    std::unique_ptr<Element> make_element() const override {
        return std::make_unique<ScrollElement>(options.axis);
    }
    std::size_t identity_salt() const override {
        return static_cast<std::size_t>(options.axis);
    }
    void update(Element &element) const override {
        static_cast<ScrollElement &>(element).start = options.start;
    }
};

struct BarNode : WrapperNode {
    using WrapperNode::WrapperNode;
    std::unique_ptr<Element> make_element() const override {
        return std::make_unique<BarElement>();
    }
};

struct SafeAreaInsetNode : WrapperNode {
    Edge edge;
    double length;
    NodePtr bar; // null for empty space
    SafeAreaInsetNode(NodePtr node,
                      SafeAreaInset inset)
        : WrapperNode(std::move(node)),
          edge(inset.edge),
          length(inset.length) {
        if (inset.content) {
            Chain content = Box(std::move(inset.content)) | Frame{.width = kInfinity};
            bar = std::make_shared<BarNode>(std::move(content).release());
        }
    }
    NodeList build_content() const override {
        return bar ? NodeList{wrapped, bar} : NodeList{wrapped};
    }
    std::unique_ptr<Element> make_element() const override {
        return std::make_unique<SafeAreaInsetElement>();
    }
    void update(Element &element) const override {
        auto &inset = static_cast<SafeAreaInsetElement &>(element);
        inset.edge = edge;
        inset.length = length;
    }
};

/// The node of Focused and of Hovered.
template <class FlagElement>
struct FlagNode : WrapperNode {
    bool on; // the committed value
    std::function<void(bool)> report;
    FlagNode(NodePtr node,
             bool value,
             std::function<void(bool)> r)
        : WrapperNode(std::move(node)),
          on(value),
          report(std::move(r)) {}
    std::unique_ptr<Element> make_element() const override {
        return std::make_unique<FlagElement>();
    }
    void update(Element &element) const override {
        static_cast<FlagElement &>(element).set(on, report);
    }
};

/// Makes the node inside its own component, so that a change of the State does not run the caller again.
template <class FlagElement>
Chain connect(Chain chain,
              StateFlag flag) {
    NodePtr wrapped = std::move(chain).release();
    auto const key = wrapped->key;
    auto node = std::make_shared<ComponentNode>(
       [wrapped, flag] {
           BuildContext::emit(std::make_shared<FlagNode<FlagElement>>(
              wrapped,
              flag.read(),
              flag.write));
       },
       0);
    node->key = key;
    return Chain{std::move(node)};
}

struct ClipNode : WrapperNode {
    Shape shape;
    ClipNode(NodePtr node,
             Shape s)
        : WrapperNode(std::move(node)),
          shape(std::move(s)) {}
    std::unique_ptr<Element> make_element() const override {
        return std::make_unique<ClipElement>();
    }
    void update(Element &element) const override {
        static_cast<ClipElement &>(element).set(shape);
    }
};

} // namespace

Chain Fill(Shape shape,
           Color color,
           std::optional<Border> border) {
    return Fill(
       std::move(shape),
       PaintStyle(color),
       border);
}
Chain Fill(Shape shape,
           PaintStyle style,
           std::optional<Border> border) {
    return Chain{std::make_shared<FillNode>(
       std::move(shape),
       style,
       border)};
}
Chain WindowDragBox(NodeBuilder content) {
    return WindowDragBox({}, std::move(content));
}
/// The options have only the place of the window buttons, and Windows has them always in the same corner.
Chain WindowDragBox(WindowDragBoxOptions,
                    NodeBuilder content) {
    Chain box = Box(std::move(content)) | Frame{
                    .width = kInfinity,
                    .height = kInfinity,
                };
    return Chain{std::make_shared<DragBoxNode>(std::move(box).release())};
}
Chain Scroll(NodeBuilder content) {
    return Scroll({}, std::move(content));
}
Chain Scroll(ScrollOptions options,
             NodeBuilder content) {
    Chain stack = options.axis == Axis::Vertical ? Column(std::move(content)) | Frame{.width = kInfinity} : Row(std::move(content));
    return Chain{std::make_shared<ScrollNode>(std::move(stack).release(), options)};
}
Chain operator|(Chain chain,
                SafeAreaInset inset) {
    return Chain{std::make_shared<SafeAreaInsetNode>(std::move(chain).release(), std::move(inset))};
}
Chain Image(std::string file,
            Fit fit) {
    return Chain{std::make_shared<ImageNode>(std::move(file), fit)};
}
Chain SelectableText(std::string text) {
    return Chain{std::make_shared<SelectableTextNode>(std::move(text))};
}
Chain Text(std::string text) {
    return Chain{std::make_shared<TextNode>(std::move(text))};
}

Chain TextField(State<std::string> text,
                TextFieldOptions options) {
    return input<TextFieldNode<false>>(std::move(text), std::move(options));
}
Chain SecureField(State<std::string> text,
                  TextFieldOptions options) {
    return input<TextFieldNode<true>>(std::move(text), std::move(options));
}
Chain TextEditor(State<std::string> text,
                 TextEditorOptions options) {
    return input<TextEditorNode>(std::move(text), std::move(options));
}

Chain operator|(Chain chain,
                Font font) {
    std::vector<LocalValue> values;
    if (font.size) {
        values.push_back(font_size.with(*font.size));
    }
    if (font.weight) {
        values.push_back(font_weight.with(*font.weight));
    }
    return wrap_locals(std::move(chain), std::move(values));
}

Chain operator|(Chain chain,
                Foreground style) {
    return wrap_locals(std::move(chain), {foreground.with(style.color)});
}

Chain operator|(Chain chain,
                MaxLines limit) {
    return wrap_locals(std::move(chain), {max_lines.with(limit.lines)});
}

namespace {

Chain click_around(Chain chain,
                   std::function<void()> action,
                   std::function<void(bool)> report) {
    // A label from outside is for this element, and not for a button inside it.
    Chain content = wrap_locals(
       std::move(chain),
       {accessibility_label.with(""), accessibility_hint.with("")});
    return Chain{std::make_shared<ClickNode>(
       std::move(content).release(),
       std::move(action),
       std::move(report))};
}

} // namespace

Chain operator|(Chain chain,
                OnClick on_click) {
    return click_around(
       std::move(chain),
       std::move(on_click.action),
       {});
}

Chain drawn_click(Chain chain,
                  std::function<void()> action,
                  State<bool> pressed) {
    return click_around(
       std::move(chain),
       std::move(action),
       [=](bool on) {
           pressed = on;
       });
}

Chain operator|(Chain chain,
                Clip clip) {
    return Chain{std::make_shared<ClipNode>(std::move(chain).release(), std::move(clip.shape))};
}

Chain operator|(Chain chain,
                Focused focused) {
    return connect<FocusElement>(std::move(chain), std::move(focused));
}
Chain operator|(Chain chain,
                Hovered hovered) {
    return connect<HoverElement>(std::move(chain), std::move(hovered));
}

} // namespace composi::ui

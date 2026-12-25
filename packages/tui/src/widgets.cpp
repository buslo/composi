#include "composi/tui/widgets.hpp"

#include "composi/tui/element.hpp"

#include "composi/composition/component.hpp"
#include "composi/composition/node.hpp"

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <utility>

namespace composi::tui {
namespace {

Element &element(PlatformHandle handle) {
    return *static_cast<Element *>(handle);
}

struct StackNode : Node {
    Element::Kind kind;
    NodeBuilder content;
    StackNode(Element::Kind k,
              NodeBuilder c)
        : kind(k),
          content(std::move(c)) {}
    void apply(PlatformHandle target) const override {
        element(target).kind = kind;
    }
    NodeList build_content() const override {
        return content_scope(content);
    }
    std::size_t identity_salt() const override {
        return content.identity() ^ static_cast<std::size_t>(kind);
    }
};

/// A node without children. It copies its description to the element.
struct LeafNode : Node {
    Element description;
    explicit LeafNode(Element d)
        : description(std::move(d)) {}
    void apply(PlatformHandle target) const override {
        element(target) = description;
    }
    std::size_t identity_salt() const override {
        return static_cast<std::size_t>(description.kind);
    }
};

Chain leaf(Element description) {
    return Chain{std::make_shared<LeafNode>(std::move(description))};
}

template <bool Element::*Flag>
struct StyleModifier : NodeModifier {
    void apply(PlatformHandle target) const override {
        NodeModifier::apply(target);
        element(target).*Flag = true;
    }
};

} // namespace

Chain Column(NodeBuilder content) {
    return Chain{std::make_shared<StackNode>(Element::Kind::Column, std::move(content))};
}
Chain Row(NodeBuilder content) {
    return Chain{std::make_shared<StackNode>(Element::Kind::Row, std::move(content))};
}

Chain Text(std::string text) {
    return leaf({
        .kind = Element::Kind::Text,
        .text = std::move(text),
    });
}

Chain Button(std::string label,
             std::function<void()> on_press) {
    return leaf({
        .kind = Element::Kind::Button,
        .text = std::move(label),
        .on_enter = std::move(on_press),
    });
}

Chain TextField(State<std::string> value,
                std::string placeholder,
                std::function<void()> on_submit) {
    std::string text = *value;
    return leaf({
        .kind = Element::Kind::TextField,
        .text = std::move(text),
        .placeholder = std::move(placeholder),
        .on_enter = std::move(on_submit),
        .on_edit = [value](std::string next) {
            value = std::move(next);
        },
    });
}

Chain operator|(Chain chain,
                Bold) {
    return wrap(std::move(chain), std::make_shared<StyleModifier<&Element::bold>>());
}
Chain operator|(Chain chain,
                Dim) {
    return wrap(std::move(chain), std::make_shared<StyleModifier<&Element::dim>>());
}

} // namespace composi::tui

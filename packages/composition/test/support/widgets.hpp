#pragma once

#include "composi/composition/chain.hpp"
#include "composi/composition/component.hpp"
#include "composi/composition/node.hpp"
#include "composi/composition/node_builder.hpp"

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <utility>

/// A small set of nodes and modifiers, in the form that a user of the package writes them.
namespace composi::test_support {

struct WindowNode : Node {
    std::string title;
    NodeBuilder content;
    WindowNode(std::string t,
               NodeBuilder c)
        : title(std::move(t)),
          content(std::move(c)) {}
    void apply(PlatformHandle) const override {}
    NodeList build_content() const override {
        return content_scope(content);
    }
    std::size_t identity_salt() const override {
        return content.identity();
    }
};
inline Chain Window(std::string title,
                    NodeBuilder content = {}) {
    return Chain{std::make_shared<WindowNode>(std::move(title), std::move(content))};
}

/// A container with an optional name. The name is its key.
struct BoxNode : Node {
    NodeBuilder content;
    explicit BoxNode(NodeBuilder c)
        : content(std::move(c)) {}
    void apply(PlatformHandle) const override {}
    NodeList build_content() const override {
        return content_scope(content);
    }
    std::size_t identity_salt() const override {
        return content.identity();
    }
};
inline Chain Box(NodeBuilder content = {}) {
    return Chain{std::make_shared<BoxNode>(std::move(content))};
}
inline Chain Box(std::string const &name,
                 NodeBuilder content = {}) {
    auto node = std::make_shared<BoxNode>(std::move(content));
    node->key = std::hash<std::string>{}(name);
    return Chain{std::move(node)};
}

struct WidthModifier : NodeModifier {
    int width;
    explicit WidthModifier(int w)
        : width(w) {}
};
struct Width {
    int width;
};
inline Chain operator|(Chain chain,
                       Width w) {
    return wrap(std::move(chain), std::make_shared<WidthModifier>(w.width));
}

} // namespace composi::test_support

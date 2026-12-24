#pragma once

#include "compose/appkit/menu.hpp"
#include "compose/composition/node.hpp"
#include "compose/composition/node_builder.hpp"

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace compose::appkit {

/// One entry of a menu. No tree can show it, so a MenuItem() in a window is an error.
struct EntryNode : Node {
    enum class Kind { Item,
                      SubMenu,
                      Divider };
    Kind kind;
    std::string title;
    std::function<void()> action;
    MenuItemOptions options;
    NodeBuilder content;
    explicit EntryNode(Kind k) : kind(k) {}
    void apply(PlatformHandle) const override {}

    /// False for a line and for a disabled item.
    bool can_choose() const { return kind == Kind::SubMenu || (kind == Kind::Item && !options.disabled); }
};
using Entries = std::vector<std::shared_ptr<EntryNode const>>;

/// Runs the content of a menu, and returns its entries.
Entries menu_entries(NodeBuilder const &content);

} // namespace compose::appkit

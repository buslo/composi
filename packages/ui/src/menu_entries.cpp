#include "composi/ui/platform/menu_entries.hpp"

#include "composi/composition/build_context.hpp"

#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <utility>

namespace composi::ui {
namespace {

/// A component in a menu is only a function here.
void collect(std::function<void()> const &body,
             Entries &entries) {
    for (NodePtr const &node : collect_nodes(body)) {
        if (auto entry = std::dynamic_pointer_cast<EntryNode const>(node)) {
            entries.push_back(std::move(entry));
        } else if (auto const *inside = node->recompose_body()) {
            collect(*inside, entries);
        } else {
            std::fputs(
               "composi: a menu can contain only a MenuItem, a SubMenu, and a MenuDivider\n",
               stderr);
        }
    }
}

} // namespace

Entries menu_entries(NodeBuilder const &content) {
    Entries entries;
    collect(content.body(), entries);
    return entries;
}

void MenuItem(std::string title,
              std::function<void()> action,
              MenuItemOptions options) {
    auto entry = std::make_shared<EntryNode>(EntryNode::Kind::Item);
    entry->title = std::move(title);
    entry->action = std::move(action);
    entry->options = std::move(options);
    BuildContext::emit(std::move(entry));
}

void SubMenu(std::string title,
             NodeBuilder content) {
    auto entry = std::make_shared<EntryNode>(EntryNode::Kind::SubMenu);
    entry->title = std::move(title);
    entry->content = std::move(content);
    BuildContext::emit(std::move(entry));
}

void MenuDivider() {
    BuildContext::emit(std::make_shared<EntryNode>(EntryNode::Kind::Divider));
}

} // namespace composi::ui

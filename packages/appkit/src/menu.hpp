#pragma once

#include "compose/composition/node_builder.hpp"
#include "compose/layout/element.hpp"
#include "compose/layout/node.hpp"

#include "compose/appkit/menu.hpp"

#import <AppKit/AppKit.h>

#include <string>
#include <utility>
#include <vector>

namespace compose::appkit {

/// The element of MenuBar(). It has no place in a window.
class MenuBarElement : public layout::Element {
public:
    MenuBarElement();
    ~MenuBarElement() override;

    using Menus = std::vector<std::pair<std::string, NodeBuilder>>;
    void set(Menus const &menus);

    /// Fills the menus again, before a key goes to them. AppKit looks for the key in the items that a menu already has.
    static void refresh_all();

protected:
    layout::Size pick_size(layout::Proposal) override { return {}; }

private:
    std::vector<NSMenuItem *> items_;
};

/// The element of Shortcut.
class ShortcutElement : public layout::WrapperElement {
public:
    ShortcutElement();
    ~ShortcutElement() override;

    Shortcut shortcut;

    /// Clicks the element in `window` that has the key of `event`. Returns false if there is none.
    static bool perform(NSEvent *event, NSWindow *window);
};

} // namespace compose::appkit

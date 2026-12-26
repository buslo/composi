#pragma once

#include "app.hpp"

#include "composi/layout/element.hpp"
#include "composi/layout/node.hpp"
#include "composi/ui/menu.hpp"

namespace composi::ui {

class WindowElement;

/// The element of MenuBar(). It has no place in a window, and it gives its menus to the app.
class MenuBarElement : public layout::Element {
public:
    ~MenuBarElement() override;
    void set(App::Menus menus);

    /// Runs the first enabled item that has this key. Returns false if there is none.
    static bool perform(KeyPress const &press);

protected:
    layout::Size pick_size(layout::Proposal) override {
        return {};
    }
};

/// The menus of the MenuBar side by side, for the top of a window. Null without a MenuBar. Call it in a component.
NodePtr window_menu();

/// Shows a menu of Windows at a place on the screen, in the light or dark mode of the system. Returns the number of the chosen item, or 0.
UINT track_menu(HMENU menu,
                layout::Point at,
                HWND owner);

/// The same as a menu of Windows, for a window that has no place for them.
void open_menu_popup(WindowElement &window);

/// The element of Shortcut.
class ShortcutElement : public layout::WrapperElement {
public:
    ShortcutElement();
    ~ShortcutElement() override;

    Shortcut shortcut;

    /// Clicks the element in `window` that has this key. Returns false if there is none.
    static bool perform(KeyPress const &press,
                        WindowElement &window);
};

} // namespace composi::ui

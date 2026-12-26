#include "menu.hpp"

#include "presentation.hpp"
#include "text_input.hpp"
#include "window.hpp"

#include "composi/composition/build_context.hpp"
#include "composi/ui/platform/component.hpp"
#include "composi/ui/platform/menu_bar.hpp"
#include "composi/ui/platform/menu_entries.hpp"
#include "composi/ui/platform/platform.hpp"

#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace composi::ui {
namespace {

/// Windows has no command key, so a Shortcut with cmd and one with control are the same.
bool matches(KeyPress const &press,
             Shortcut const &shortcut) {
    return press == KeyPress{.key = shortcut.key, .command = shortcut.command || shortcut.control, .shift = shortcut.shift, .option = shortcut.option};
}

std::function<void()> find_action(NodeBuilder const &content,
                                  KeyPress const &press) {
    for (auto const &entry : menu_entries(content)) {
        if (entry->kind == EntryNode::Kind::SubMenu) {
            if (auto action = find_action(entry->content, press)) {
                return action;
            }
        } else if (entry->can_choose() && entry->options.shortcut && matches(press, *entry->options.shortcut)) {
            return entry->action;
        }
    }
    return {};
}

/// All live elements, on the one UI thread.
std::vector<ShortcutElement *> &elements() {
    static std::vector<ShortcutElement *> all;
    return all;
}

/// Clicks the first element below `element` that accepts it.
bool activate(layout::Element &element,
              WindowElement const &window) {
    if (auto *visual = dynamic_cast<Visual *>(&element); visual != nullptr && visual->window() == &window && !OverlayElement::covers(*visual) && visual->activate()) {
        return true;
    }
    for (layout::Element *child : element.children()) {
        if (dynamic_cast<OverlayElement *>(child) == nullptr && activate(*child, window)) {
            return true;
        }
    }
    return false;
}

/// True if a text input must get a key without Ctrl and Alt.
bool belongs_to_input(std::string const &key,
                      WindowElement const &window) {
    auto const *input = dynamic_cast<TextBoxElement const *>(window.focused());
    if (input == nullptr || input->kind() == TextBoxElement::Kind::Selectable) {
        return false;
    }
    bool const dialog_key = key == kReturnKey || key == kEscapeKey;
    return input->kind() == TextBoxElement::Kind::Editor || !dialog_key;
}

/// Fills a menu of Windows. The number of an item is its place in `actions`, plus one.
HMENU make_popup(NodeBuilder const &content,
                 std::vector<std::function<void()>> &actions) {
    HMENU const menu = CreatePopupMenu();
    for (auto const &entry : menu_entries(content)) {
        if (entry->kind == EntryNode::Kind::Divider) {
            AppendMenuW(
               menu,
               MF_SEPARATOR,
               0,
               nullptr);
            continue;
        }
        std::wstring title;
        for (wchar_t const letter : wide(entry->title)) {
            title += letter;
            if (letter == L'&') {
                title += letter; // one alone underlines the next letter
            }
        }
        if (entry->kind == EntryNode::Kind::SubMenu) {
            AppendMenuW(
               menu,
               MF_POPUP,
               reinterpret_cast<UINT_PTR>(make_popup(entry->content, actions)),
               title.c_str());
            continue;
        }
        if (entry->options.shortcut) {
            title += L"\t" + wide(shortcut_label(*entry->options.shortcut));
        }
        actions.push_back(entry->action);
        AppendMenuW(
           menu,
           MF_STRING | (entry->options.disabled ? MF_GRAYED : 0) | (entry->options.checked ? MF_CHECKED : 0),
           actions.size(),
           title.c_str());
    }
    return menu;
}

using SetMode = int(WINAPI *)(int);
using FlushMenus = void(WINAPI *)();

/// Windows shows each menu in light mode until the program asks for the mode of the system. Only uxtheme.dll can do this, with functions
/// that have a number and no name. Without them, the menu stays light.
void follow_system_mode() {
    constexpr int kAllowDark = 1; // before Windows 10, version 1903, the parameter is a bool
    static HMODULE const library = LoadLibraryExW(
       L"uxtheme.dll",
       nullptr,
       LOAD_LIBRARY_SEARCH_SYSTEM32);
    static auto const set_mode = reinterpret_cast<SetMode>(GetProcAddress(
       library,
       MAKEINTRESOURCEA(135)));
    static auto const flush = reinterpret_cast<FlushMenus>(GetProcAddress(
       library,
       MAKEINTRESOURCEA(136)));
    if (set_mode != nullptr && flush != nullptr) {
        set_mode(kAllowDark);
        flush(); // the user can change the mode while the app runs
    }
}

} // namespace

UINT track_menu(HMENU menu,
                Point at,
                HWND owner) {
    follow_system_mode();
    return static_cast<UINT>(TrackPopupMenu(
       menu,
       TPM_RETURNCMD | TPM_RIGHTBUTTON,
       static_cast<int>(at.x),
       static_cast<int>(at.y),
       0,
       owner,
       nullptr));
}

MenuBarElement::~MenuBarElement() {
    if (App *app = App::current()) {
        app->set_menus({});
    }
}

void MenuBarElement::set(App::Menus menus) {
    App::current()->set_menus(std::move(menus));
}

bool MenuBarElement::perform(KeyPress const &press) {
    for (auto const &[title, content] : App::current()->menus_now()) {
        if (auto const action = find_action(content, press)) {
            action();
            return true;
        }
    }
    return false;
}

NodePtr window_menu() {
    App::Menus const menus = App::current()->menus();
    if (menus.empty()) {
        return nullptr;
    }
    return layout::Row({.spacing = 0}, [menus] {
               for (auto const &[title, content] : menus) {
                   menu_title(title, content);
               }
           })
       .release();
}

void open_menu_popup(WindowElement &window) {
    std::vector<std::function<void()>> actions;
    HMENU const menu = CreatePopupMenu();
    for (auto const &[title, content] : App::current()->menus_now()) {
        AppendMenuW(
           menu,
           MF_POPUP,
           reinterpret_cast<UINT_PTR>(make_popup(content, actions)),
           wide(title).c_str());
    }
    UINT const chosen = track_menu(
       menu,
       window.to_screen({8, 8}),
       window.handle());
    DestroyMenu(menu);
    // An update can close the window while the menu is open, so do not use `window` from here on.
    if (chosen > 0 && actions[chosen - 1]) {
        actions[chosen - 1]();
    }
}

ShortcutElement::ShortcutElement() {
    elements().push_back(this);
}
ShortcutElement::~ShortcutElement() {
    std::erase(elements(), this);
}

bool ShortcutElement::perform(KeyPress const &press,
                              WindowElement &window) {
    for (ShortcutElement *element : elements()) {
        Shortcut const &shortcut = element->shortcut;
        if (!matches(press, shortcut) || (!press.command && !press.option && belongs_to_input(press.key, window))) {
            continue;
        }
        if (activate(*element, window)) {
            return true; // the action only stages its writes, but do not use `elements()` after it
        }
    }
    return false;
}

namespace {

struct ShortcutNode : layout::WrapperNode {
    Shortcut shortcut;
    ShortcutNode(NodePtr node,
                 Shortcut s)
        : WrapperNode(std::move(node)),
          shortcut(std::move(s)) {}
    std::unique_ptr<layout::Element> make_element() const override {
        return std::make_unique<ShortcutElement>();
    }
    void update(layout::Element &element) const override {
        static_cast<ShortcutElement &>(element).shortcut = shortcut;
    }
};

struct MenuBarNode : layout::LayoutNode {
    App::Menus menus;
    explicit MenuBarNode(App::Menus m)
        : menus(std::move(m)) {}
    std::unique_ptr<layout::Element> make_element() const override {
        return std::make_unique<MenuBarElement>();
    }
    void update(layout::Element &element) const override {
        static_cast<MenuBarElement &>(element).set(menus);
    }
};

} // namespace

Chain operator|(Chain chain,
                Shortcut shortcut) {
    return Chain{std::make_shared<ShortcutNode>(std::move(chain).release(), std::move(shortcut))};
}

Chain MenuBar(NodeBuilder content) {
    return component([=] {
        App::Menus menus;
        for (auto const &entry : menu_entries(content)) {
            if (entry->kind != EntryNode::Kind::SubMenu) {
                throw std::logic_error("composi: a MenuBar can contain only a SubMenu at the top");
            }
            menus.emplace_back(entry->title, entry->content);
        }
        BuildContext::emit(std::make_shared<MenuBarNode>(std::move(menus)));
    });
}

} // namespace composi::ui

#include "menu.hpp"

#include "composi/ui/platform/component.hpp"
#include "composi/ui/platform/menu_entries.hpp"
#include "input.hpp"
#include "popup.hpp"
#include "presentation.hpp"
#include "text.hpp"

#include "composi/composition/build_context.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

/// A menu of the MenuBar. It fills itself when it opens.
@interface ComposiMenu : NSMenu <NSMenuDelegate>
@property(nonatomic) composi::NodeBuilder content;
- (void)fill;
- (void)fillAll; // with the menus inside it
@end

@interface ComposiMenuItem : NSMenuItem
@property(nonatomic) std::function<void()> run;
@end

@implementation ComposiMenuItem

- (void)perform:(id)__unused sender {
    std::function<void()> const run = _run; // a copy, because the action can replace the original
    if (run) {
        run();
    }
}

@end

namespace composi::ui {
namespace {

NSEventModifierFlags native_flags(Shortcut const &shortcut) {
    return (shortcut.command ? NSEventModifierFlagCommand : 0) | (shortcut.shift ? NSEventModifierFlagShift : 0) | (shortcut.option ? NSEventModifierFlagOption : 0) | (shortcut.control ? NSEventModifierFlagControl : 0);
}

NSMenu *make_menu(NodeBuilder content);

NSMenuItem *make_item(EntryNode const &entry) {
    if (entry.kind == EntryNode::Kind::Divider) {
        return NSMenuItem.separatorItem;
    }
    ComposiMenuItem *item = [[ComposiMenuItem alloc] initWithTitle:native_string(entry.title) action:nil keyEquivalent:@""];
    if (entry.kind == EntryNode::Kind::SubMenu) {
        item.submenu = make_menu(entry.content);
        item.submenu.title = item.title; // the menu bar shows this one
        return item;
    }
    item.run = entry.action;
    item.target = item;
    item.action = @selector(perform:);
    item.enabled = !entry.options.disabled;
    item.state = entry.options.checked ? NSControlStateValueOn : NSControlStateValueOff;
    if (auto const &shortcut = entry.options.shortcut) {
        item.keyEquivalent = native_key(shortcut->key);
        item.keyEquivalentModifierMask = native_flags(*shortcut);
    }
    return item;
}

} // namespace
} // namespace composi::ui

@implementation ComposiMenu

- (void)fill {
    [self removeAllItems];
    for (auto const &entry : composi::ui::menu_entries(_content)) {
        [self addItem:composi::ui::make_item(*entry)];
    }
}

- (void)fillAll {
    [self fill];
    for (NSMenuItem *item in self.itemArray) {
        [static_cast<ComposiMenu *>(item.submenu) fillAll];
    }
}

- (void)menuNeedsUpdate:(NSMenu *)__unused menu {
    [self fill];
}

@end

namespace composi::ui {

namespace {

NSMenu *make_menu(NodeBuilder content) {
    ComposiMenu *menu = [[ComposiMenu alloc] initWithTitle:@""];
    menu.autoenablesItems = NO;
    menu.content = std::move(content);
    menu.delegate = menu;
    return menu;
}

} // namespace

namespace {

std::vector<MenuBarElement *> &menu_bars() {
    static std::vector<MenuBarElement *> all;
    return all;
}

} // namespace

MenuBarElement::MenuBarElement() {
    menu_bars().push_back(this);
}

MenuBarElement::~MenuBarElement() {
    std::erase(menu_bars(), this);
    set({});
}

void MenuBarElement::refresh_all() {
    for (MenuBarElement *bar : menu_bars()) {
        for (NSMenuItem *item : bar->items_) {
            [static_cast<ComposiMenu *>(item.submenu) fillAll];
        }
    }
}

void MenuBarElement::set(Menus const &menus) {
    if (menus.size() != items_.size()) {
        for (NSMenuItem *item : items_) {
            [item.menu removeItem:item];
        }
        items_.clear();
        for (std::size_t i = 0; i < menus.size(); ++i) {
            NSMenuItem *item = [[NSMenuItem alloc] init];
            item.submenu = make_menu({});
            [NSApp.mainMenu addItem:item];
            items_.push_back(item);
        }
    }
    for (std::size_t i = 0; i < menus.size(); ++i) {
        items_[i].title = native_string(menus[i].first);
        items_[i].submenu.title = items_[i].title;
        static_cast<ComposiMenu *>(items_[i].submenu).content = menus[i].second;
    }
}

namespace {

/// All live elements, on the one UI thread.
std::vector<ShortcutElement *> &elements() {
    static std::vector<ShortcutElement *> all;
    return all;
}

/// Clicks the first element below `element` that accepts it. `window` is a window of the app, and not a popup.
bool activate(layout::Element &element,
              NSWindow *window) {
    if (auto *visual = dynamic_cast<Visual *>(&element); visual != nullptr && owner_of(visual->view().window) == window && !OverlayElement::covers(visual->view()) && visual->activate()) {
        return true;
    }
    for (layout::Element *child : element.children()) {
        if (dynamic_cast<OverlayElement *>(child) == nullptr && activate(*child, window)) {
            return true;
        }
    }
    return false;
}

/// True if a text input must get a key without cmd and control.
bool belongs_to_input(std::string const &key,
                      NSWindow *window) {
    if (![window.firstResponder isKindOfClass:NSTextView.class]) {
        return false;
    }
    auto *input = static_cast<NSTextView *>(window.firstResponder);
    if (!input.editable) {
        return false; // a SelectableText
    }
    bool const dialog_key = key == kReturnKey || key == kEscapeKey;
    return !input.fieldEditor || input.hasMarkedText || !dialog_key; // an input method uses these keys for its marked text
}

} // namespace

ShortcutElement::ShortcutElement() {
    elements().push_back(this);
}
ShortcutElement::~ShortcutElement() {
    std::erase(elements(), this);
}

bool ShortcutElement::perform(NSEvent *event,
                              NSWindow *window) {
    NSWindow *owner = owner_of(window);
    if (owner == nil) {
        return false;
    }
    KeyPress const press = key_press(event);
    for (ShortcutElement *element : elements()) {
        Shortcut const &shortcut = element->shortcut;
        if (press != KeyPress{shortcut.key, shortcut.command, shortcut.shift, shortcut.option, shortcut.control}) {
            continue;
        }
        if (!shortcut.command && !shortcut.control && belongs_to_input(press.key, OverlayElement::key_window(owner))) {
            continue;
        }
        if (activate(*element, owner)) {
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
    MenuBarElement::Menus menus;
    explicit MenuBarNode(MenuBarElement::Menus m)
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
        MenuBarElement::Menus menus;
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

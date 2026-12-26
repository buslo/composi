#include "input.hpp"

#include "composi/ui/platform/locals.hpp"

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace composi::ui {
namespace {

struct NamedKey {
    char const *name;
    WPARAM code;
};

constexpr std::array kNamedKeys{
    NamedKey{kReturnKey, VK_RETURN},
    NamedKey{kEscapeKey, VK_ESCAPE},
    NamedKey{kTabKey, VK_TAB},
    NamedKey{kSpaceKey, VK_SPACE},
    NamedKey{kBackspaceKey, VK_BACK},
    NamedKey{kDeleteKey, VK_DELETE},
    NamedKey{kLeftKey, VK_LEFT},
    NamedKey{kRightKey, VK_RIGHT},
    NamedKey{kUpKey, VK_UP},
    NamedKey{kDownKey, VK_DOWN},
    NamedKey{kHomeKey, VK_HOME},
    NamedKey{kEndKey, VK_END},
    NamedKey{kPageUpKey, VK_PRIOR},
    NamedKey{kPageDownKey, VK_NEXT},
};

std::string key_name(WPARAM virtual_key) {
    for (NamedKey const &named : kNamedKeys) {
        if (named.code == virtual_key) {
            return named.name;
        }
    }
    // The high bit marks a key that only adds an accent to the next one.
    UINT const character = MapVirtualKeyW(
                              static_cast<UINT>(virtual_key),
                              MAPVK_VK_TO_CHAR)
                           & 0x7FFFFFFF;
    if (character < 32 || character > 0xFFFF) {
        return "";
    }
    auto letter = static_cast<wchar_t>(character);
    CharLowerBuffW(&letter, 1);
    return narrow({&letter, 1});
}

template <class Element, class Action>
struct InputNode : layout::WrapperNode {
    Action action;
    InputNode(NodePtr node,
              Action a)
        : WrapperNode(std::move(node)),
          action(std::move(a)) {}
    std::unique_ptr<layout::Element> make_element() const override {
        return std::make_unique<Element>();
    }
    void update(layout::Element &element) const override {
        auto &input = static_cast<Element &>(element);
        input.action = action;
        input.enabled = !is_disabled.current();
    }
};

using KeyAction = std::function<bool(KeyPress const &)>;

struct ControlKeysNode : InputNode<KeyElement, KeyAction> {
    KeyFocus focus;
    ControlKeysNode(NodePtr node,
                    KeyFocus f,
                    KeyAction a)
        : InputNode(
             std::move(node),
             std::move(a)),
          focus(f) {}
    void update(layout::Element &element) const override {
        InputNode::update(element);
        static_cast<KeyElement &>(element).control = focus;
    }
};

} // namespace

std::optional<UINT> key_code(std::string const &key) {
    for (NamedKey const &named : kNamedKeys) {
        if (named.name == key) {
            return static_cast<UINT>(named.code);
        }
    }
    std::wstring const letter = wide(key);
    SHORT const found = letter.size() == 1 ? VkKeyScanW(letter[0]) : SHORT{-1};
    return found != -1 ? std::optional<UINT>(LOBYTE(found)) : std::nullopt;
}

KeyPress key_press(WPARAM virtual_key) {
    auto const is_down = [](int key) {
        return GetKeyState(key) < 0;
    };
    return {
        .key = key_name(virtual_key),
        .command = is_down(VK_CONTROL),
        .shift = is_down(VK_SHIFT),
        .option = is_down(VK_MENU),
    };
}

bool DragElement::press(Pointer const &pointer) {
    if (!enabled) {
        return true;
    }
    dragging_ = true;
    origin_ = rect_in_window().origin;
    start_ = pointer.at;
    report(DragPhase::Begin, pointer);
    return true;
}

void DragElement::report(DragPhase phase,
                         Pointer const &pointer) {
    dragging_ = dragging_ && enabled;
    if (!dragging_) {
        return;
    }
    dragging_ = phase != DragPhase::End;
    Point const at = pointer.at + rect_in_window().origin - origin_; // the drag itself can move the element
    auto const run = action;                                         // a copy, because the action can replace the original
    if (run) {
        run({
            phase,
            at,
            start_,
            rect().size,
            (pointer.keys & MK_CONTROL) != 0,
            (pointer.keys & MK_SHIFT) != 0,
            pointer.clicks,
        });
    }
}

bool KeyElement::key(KeyPress const &press) {
    auto const run = action; // a copy, because the action can replace the original
    return enabled && run && run(press);
}

Chain control_keys(Chain chain,
                   KeyFocus focus,
                   KeyAction action) {
    return Chain{std::make_shared<ControlKeysNode>(
       std::move(chain).release(),
       focus,
       std::move(action))};
}

Chain operator|(Chain chain,
                OnDrag on_drag) {
    return Chain{std::make_shared<InputNode<DragElement, std::function<void(Drag const &)>>>(
       std::move(chain).release(),
       std::move(on_drag.action))};
}
Chain operator|(Chain chain,
                OnKey on_key) {
    return Chain{std::make_shared<InputNode<KeyElement, KeyAction>>(
       std::move(chain).release(),
       std::move(on_key.action))};
}

} // namespace composi::ui

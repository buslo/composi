#include "global_shortcut.hpp"

#include "text.hpp"

#include "composi/layout/node.hpp"
#include "composi/ui/input.hpp"
#include "composi/ui/platform/platform.hpp"

#import <AppKit/AppKit.h>
#import <Carbon/Carbon.h>

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>

namespace composi::ui {
namespace {

struct NamedCode {
    char const *name;
    unsigned code;
};

/// These keys have the same number on each keyboard.
constexpr std::array kNamedCodes{
    NamedCode{kReturnKey, kVK_Return},
    NamedCode{kEscapeKey, kVK_Escape},
    NamedCode{kTabKey, kVK_Tab},
    NamedCode{kSpaceKey, kVK_Space},
    NamedCode{kBackspaceKey, kVK_Delete},
    NamedCode{kDeleteKey, kVK_ForwardDelete},
    NamedCode{kLeftKey, kVK_LeftArrow},
    NamedCode{kRightKey, kVK_RightArrow},
    NamedCode{kUpKey, kVK_UpArrow},
    NamedCode{kDownKey, kVK_DownArrow},
    NamedCode{kHomeKey, kVK_Home},
    NamedCode{kEndKey, kVK_End},
    NamedCode{kPageUpKey, kVK_PageUp},
    NamedCode{kPageDownKey, kVK_PageDown},
};

/// All live elements, on the one UI thread.
std::unordered_map<unsigned, GlobalShortcutElement *> &elements() {
    static std::unordered_map<unsigned, GlobalShortcutElement *> all;
    return all;
}

OSStatus pressed(EventHandlerCallRef,
                 EventRef event,
                 void *) {
    EventHotKeyID id{};
    GetEventParameter(
       event,
       kEventParamDirectObject,
       typeEventHotKeyID,
       nullptr,
       sizeof id,
       nullptr,
       &id);
    if (auto const found = elements().find(id.id); found != elements().end()) {
        std::function<void()> const action = found->second->action; // a copy, because the action can replace the original
        if (action) {
            action();
        }
    }
    return noErr;
}

struct GlobalShortcutNode : layout::LayoutNode {
    Shortcut shortcut;
    std::function<void()> action;
    GlobalShortcutNode(Shortcut s,
                       std::function<void()> a)
        : shortcut(std::move(s)),
          action(std::move(a)) {}
    std::unique_ptr<layout::Element> make_element() const override {
        return std::make_unique<GlobalShortcutElement>();
    }
    void update(layout::Element &element) const override {
        auto &target = static_cast<GlobalShortcutElement &>(element);
        target.action = action;
        target.set(shortcut);
    }
};

} // namespace

std::optional<unsigned> key_code(std::string const &key) {
    for (NamedCode const &named : kNamedCodes) {
        if (named.name == key) {
            return named.code;
        }
    }
    // The place of a letter depends on the language of the keyboard.
    TISInputSourceRef source = TISCopyCurrentKeyboardLayoutInputSource();
    auto const *data = static_cast<CFDataRef>(TISGetInputSourceProperty(
       source,
       kTISPropertyUnicodeKeyLayoutData));
    std::optional<unsigned> found;
    for (UInt16 code = 0; data != nullptr && code < 128 && !found; ++code) {
        UInt32 dead_keys = 0;
        std::array<UniChar, 4> letters{};
        UniCharCount count = 0;
        UCKeyTranslate(
           reinterpret_cast<UCKeyboardLayout const *>(CFDataGetBytePtr(data)),
           code,
           kUCKeyActionDown,
           0,
           LMGetKbdType(),
           kUCKeyTranslateNoDeadKeysMask,
           &dead_keys,
           letters.size(),
           &count,
           letters.data());
        if (count > 0 && [[NSString stringWithCharacters:letters.data() length:count] isEqualToString:native_string(key)]) {
            found = code;
        }
    }
    CFRelease(source);
    return found;
}

GlobalShortcutElement::~GlobalShortcutElement() {
    remove();
}

void GlobalShortcutElement::remove() {
    elements().erase(id_);
    if (hot_key_ != nullptr) {
        UnregisterEventHotKey(std::exchange(hot_key_, nullptr));
    }
}

void GlobalShortcutElement::set(Shortcut const &shortcut) {
    if (shortcut_ == shortcut) {
        return;
    }
    static bool const is_listening = [] {
        EventTypeSpec const type{kEventClassKeyboard, kEventHotKeyPressed};
        return InstallEventHandler(
                  GetApplicationEventTarget(),
                  pressed,
                  1,
                  &type,
                  nullptr,
                  nullptr)
               == noErr;
    }();
    static unsigned count = 0;
    remove();
    shortcut_ = shortcut;
    id_ = ++count;
    unsigned const flags = (shortcut.command ? cmdKey : 0) | (shortcut.shift ? shiftKey : 0) | (shortcut.option ? optionKey : 0) | (shortcut.control ? controlKey : 0);
    auto const code = key_code(shortcut.key);
    if (!is_listening || !code || RegisterEventHotKey(*code, flags, {'cmps', id_}, GetApplicationEventTarget(), 0, &hot_key_) != noErr) {
        NSLog(
           @"composi: the global shortcut %@ is not possible",
           native_string(shortcut_label(shortcut)));
        return;
    }
    elements().emplace(id_, this);
}

Chain GlobalShortcut(Shortcut shortcut,
                     std::function<void()> action) {
    return Chain{std::make_shared<GlobalShortcutNode>(std::move(shortcut), std::move(action))};
}

} // namespace composi::ui

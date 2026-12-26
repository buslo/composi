#include "global_shortcut.hpp"

#include "input.hpp"

#include "composi/layout/node.hpp"
#include "composi/ui/platform/platform.hpp"

#include <cstdio>
#include <functional>
#include <memory>
#include <utility>

namespace composi::ui {
namespace {

constexpr int kKeyId = 1; // each element has its own window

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

GlobalShortcutElement::GlobalShortcutElement() {
    static wchar_t const *const name = [] {
        WNDCLASSW type{};
        type.lpfnWndProc = handle_message;
        type.hInstance = GetModuleHandleW(nullptr);
        type.lpszClassName = L"composi.shortcut";
        winrt::check_bool(RegisterClassW(&type));
        return type.lpszClassName;
    }();
    handle_ = CreateWindowExW(
       0,
       name,
       L"",
       0,
       0,
       0,
       0,
       0,
       HWND_MESSAGE,
       nullptr,
       GetModuleHandleW(nullptr),
       nullptr);
    winrt::check_pointer(handle_);
    SetWindowLongPtrW(
       handle_,
       GWLP_USERDATA,
       reinterpret_cast<LONG_PTR>(this));
}

GlobalShortcutElement::~GlobalShortcutElement() {
    UnregisterHotKey(handle_, kKeyId);
    SetWindowLongPtrW(
       handle_,
       GWLP_USERDATA,
       0);
    DestroyWindow(handle_);
}

void GlobalShortcutElement::set(Shortcut const &shortcut) {
    if (shortcut_ == shortcut) {
        return;
    }
    UnregisterHotKey(handle_, kKeyId);
    shortcut_ = shortcut;
    // `command` is Ctrl, as in each other shortcut.
    UINT const flags = MOD_NOREPEAT | (shortcut.command || shortcut.control ? MOD_CONTROL : 0) | (shortcut.shift ? MOD_SHIFT : 0) | (shortcut.option ? MOD_ALT : 0);
    auto const code = key_code(shortcut.key);
    if (!code || RegisterHotKey(handle_, kKeyId, flags, *code) == FALSE) {
        std::fprintf(
           stderr,
           "composi: the global shortcut %s is not possible\n",
           shortcut_label(shortcut).c_str());
    }
}

LRESULT CALLBACK GlobalShortcutElement::handle_message(HWND window,
                                                       UINT message,
                                                       WPARAM wparam,
                                                       LPARAM lparam) noexcept {
    auto *element = reinterpret_cast<GlobalShortcutElement *>(GetWindowLongPtrW(
       window,
       GWLP_USERDATA));
    if (message == WM_HOTKEY && element != nullptr) {
        std::function<void()> const action = element->action; // a copy, because the action can replace the original
        if (action) {
            action();
        }
        return 0;
    }
    return DefWindowProcW(
       window,
       message,
       wparam,
       lparam);
}

Chain GlobalShortcut(Shortcut shortcut,
                     std::function<void()> action) {
    return Chain{std::make_shared<GlobalShortcutNode>(std::move(shortcut), std::move(action))};
}

} // namespace composi::ui

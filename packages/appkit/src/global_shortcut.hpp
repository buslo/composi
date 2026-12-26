#pragma once

#include "composi/layout/element.hpp"
#include "composi/ui/menu.hpp"

#include <functional>
#include <optional>
#include <string>

struct OpaqueEventHotKeyRef;

namespace composi::ui {

/// The number of a key on the keyboard of the user, or nothing if it has no such key.
std::optional<unsigned> key_code(std::string const &key);

/// The element of GlobalShortcut(). It has no place in a window.
class GlobalShortcutElement : public layout::Element {
public:
    ~GlobalShortcutElement() override;

    void set(Shortcut const &shortcut);
    std::function<void()> action;

    bool is_active() const {
        return hot_key_ != nullptr;
    }

protected:
    layout::Size pick_size(layout::Proposal) override {
        return {};
    }

private:
    void remove();

    std::optional<Shortcut> shortcut_;
    unsigned id_ = 0;
    OpaqueEventHotKeyRef *hot_key_ = nullptr;
};

} // namespace composi::ui

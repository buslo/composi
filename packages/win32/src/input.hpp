#pragma once

#include "visual.hpp"

#include "composi/layout/node.hpp"
#include "composi/ui/input.hpp"
#include "composi/ui/platform/look.hpp"

#include <functional>
#include <optional>
#include <string>

namespace composi::ui {

/// The key of a WM_KEYDOWN, with the modifiers that are down now. Ctrl is `command`, because it has the same place in the shortcuts of Windows.
/// The key is empty if composi has no name for it.
KeyPress key_press(WPARAM virtual_key);

/// The number of a key on the keyboard of the user, or nothing if it has no such key.
std::optional<UINT> key_code(std::string const &key);

/// The element of OnDrag.
class DragElement : public layout::WrapperElement, public ContainerPart {
public:
    std::function<void(Drag const &)> action;
    bool enabled = true;

    Hits hits() const override {
        return Hits::All;
    }
    bool takes_press() const override {
        return true;
    }
    bool lets_drag_out() const override {
        return false;
    }
    bool press(Pointer const &pointer) override;
    void drag(Pointer const &pointer) override {
        report(DragPhase::Move, pointer);
    }
    void release(Pointer const &pointer) override {
        report(DragPhase::End, pointer);
    }

private:
    void report(DragPhase phase,
                Pointer const &pointer);

    bool dragging_ = false;
    Point origin_; // the top left corner in the window, at the press
    Point start_;
};

/// The element of OnKey.
class KeyElement : public layout::WrapperElement, public ContainerPart {
public:
    std::function<bool(KeyPress const &)> action;
    bool enabled = true;
    std::optional<KeyFocus> control; // without a value, the element takes the focus from Tab and from a click

    Hits hits() const override {
        return Hits::All;
    }
    bool takes_press() const override {
        return takes_focus_from_click();
    }
    bool accepts_focus() const override {
        return enabled && control != KeyFocus::Inside;
    }
    bool takes_focus_from_click() const override {
        return enabled && !control;
    }
    bool shows_focus_ring() const override {
        return control.has_value();
    }
    bool key(KeyPress const &press) override;
};

} // namespace composi::ui

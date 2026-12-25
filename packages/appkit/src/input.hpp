#pragma once

#include "compose/ui/platform/look.hpp"
#include "visual.hpp"

#include "compose/layout/node.hpp"
#include "compose/ui/input.hpp"

#include <functional>
#include <optional>
#include <string>

@class ComposeDragSourceView;
@class ComposeKeyView;

namespace compose::ui {

/// The key of an event, with its modifiers.
KeyPress key_press(NSEvent *event);

/// The string that a menu item needs for a key of input.hpp.
NSString *native_key(std::string const &key);

/// The element of OnDrag.
class DragElement : public layout::WrapperElement, public Visual {
public:
    DragElement();
    ~DragElement() override;

    std::function<void(Drag const &)> action;
    bool enabled = true;

    NSView *view() const override;
    CALayer *layer() const override;

private:
    ComposeDragSourceView *view_;
};

/// The element of OnKey.
class KeyElement : public layout::WrapperElement, public Visual {
public:
    KeyElement();
    ~KeyElement() override;

    std::function<bool(KeyPress const &)> action;
    bool enabled = true;
    std::optional<KeyFocus> control; // without a value, the element takes the focus from Tab and from a click

    NSView *view() const override;
    NSView *focus_view() const override { return enabled && control != KeyFocus::Inside ? view() : nil; }
    CALayer *layer() const override;

private:
    ComposeKeyView *view_;
};

} // namespace compose::ui

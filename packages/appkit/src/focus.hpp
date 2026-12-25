#pragma once

#include "composi/layout/node.hpp"

#import <AppKit/AppKit.h>

#include <functional>

namespace composi::ui {

/// The element of Focused: it keeps the State and the focus of its content the same.
class FocusElement : public layout::WrapperElement {
public:
    FocusElement();
    ~FocusElement() override;

    /// `focused` is the committed value of the State. `report` writes a new value to it.
    void set(bool focused,
             std::function<void(bool)> report);

    /// Moves the focus where a State changed since the last call. The views must be in their windows.
    static void apply_all();

    /// Writes each change of the focus to its State.
    static void report_all();

    /// The view that has the focus in `window`. For a text field, that is the field and not its editor.
    static NSResponder *focused_view(NSWindow *window);

    /// The first view below `element` that Tab can reach, or nil.
    static NSView *first_key_view(layout::Element const &element);

    /// True if `view`, or a view inside it, has the focus. This is cheap.
    static bool is_in(NSView *view);

    /// True if a view of `element`, or of an element inside it, has the focus. This walks the tree.
    static bool is_in(layout::Element const &element);

private:
    std::function<void(bool)> report_;
    bool state_ = false;   // the value of the State, as far as this element knows
    bool changed_ = false; // the app changed the State, and the focus did not follow yet
};

} // namespace composi::ui

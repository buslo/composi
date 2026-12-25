#pragma once

#include "visual.hpp"

#include "composi/layout/node.hpp"
#include "composi/ui/drag_drop.hpp"

#import <AppKit/AppKit.h>

#include <any>
#include <functional>
#include <typeinfo>

@class ComposiDraggableView;
@class ComposiDropView;

namespace composi::ui {

/// The value that the user drags from this app. The pasteboard cannot hold a C++ value, so it has only a mark.
class DragSession {
public:
    static void begin(std::any value);
    static void end();
    static bool is_active();
};

/// What the pasteboard gets for a value: one item for each file, or one for another value.
NSArray<id<NSPasteboardWriting>> *drag_items(std::any const &value);

/// The element of Draggable.
class DraggableElement : public layout::WrapperElement, public Visual {
public:
    DraggableElement();
    ~DraggableElement() override;

    std::any value;
    bool enabled = true;

    NSView *view() const override;
    CALayer *layer() const override;

private:
    ComposiDraggableView *view_;
};

/// The element of DropTarget.
class DropElement : public layout::WrapperElement, public Visual {
public:
    DropElement();
    ~DropElement() override;

    std::type_info const *type = nullptr;
    std::function<void(std::any const &)> action;
    std::function<void(bool)> over;
    bool enabled = true;

    NSView *view() const override;
    CALayer *layer() const override;

    // AppKit asks only the innermost view that knows the type of the pasteboard. These functions look for the nearest target
    // around `view` that accepts the value. An input gives `keeps_text`, and then no target gets a text.

    /// Writes `over` of the target, and returns what the drop does.
    static NSDragOperation enter(NSView *view,
                                 id<NSDraggingInfo> info,
                                 bool keeps_text = false);
    static void leave();
    static bool drop(NSView *view,
                     id<NSDraggingInfo> info,
                     bool keeps_text = false);

private:
    ComposiDropView *view_;
};

} // namespace composi::ui

/// A text view that gives a drop to the DropTarget around it, for example a file. It keeps a text.
@interface ComposiDropTextView : NSTextView

/// The editor for the text fields of one window, or nil if `client` keeps the standard one. `editor` keeps it for the next call.
+ (NSTextView *)editorFor:(id)client in:(ComposiDropTextView * __strong *)editor;
@end

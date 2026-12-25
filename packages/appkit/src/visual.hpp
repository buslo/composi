#pragma once

#include "composi/layout/element.hpp"

#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>

namespace composi::ui {

/// True while the reconciler removes an element with a way out. See transition.hpp.
inline bool keeps_views = false;

/// Removes the view or the layer of an element that goes away. Call it in the destructor.
inline void detach(NSView *view) {
    if (!keeps_views) {
        [view removeFromSuperview];
    }
}
inline void detach(CALayer *layer) {
    if (!keeps_views) {
        [layer removeFromSuperlayer];
    }
}

/// The part of an element that the user sees: a layer, or a view if the element has an event.
/// An element without this class, such as a Row, exists only for the layout.
class Visual {
public:
    virtual ~Visual() = default;

    /// The view, or nil if the element is only a layer.
    virtual NSView *view() const {
        return nil;
    }
    virtual CALayer *layer() const = 0;

    /// The view that gets the keys, or nil if the element does not accept the focus.
    virtual NSView *focus_view() const {
        return nil;
    }

    /// The view that gets the layers and the views of the children. A scroll view has its own view for them.
    virtual NSView *content_view() const {
        return view();
    }

    /// Does the same as a click, for a Shortcut. Returns false if the element has no click or is disabled.
    virtual bool activate() {
        return false;
    }

    /// True if the layer can have a size between two others, for an animation. A text cannot, because it would stretch.
    virtual bool can_resize() const {
        return false;
    }

    /// True for a text. Its size changes at once, so an animation keeps the edge or the center that stays in place.
    virtual bool keeps_alignment() const {
        return false;
    }

    /// The layers inside this one that the element places by itself, or nil. An animation moves each one from its old place.
    virtual NSArray<CALayer *> *parts() const {
        return nil;
    }

    /// Runs after each layout, when the layer has its frame and its scale.
    virtual void placed() {}

    /// Runs when the light or dark appearance changes.
    virtual void appearance_changed() {}
};

} // namespace composi::ui

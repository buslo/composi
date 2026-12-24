#pragma once

#include "compose/appkit/accessibility.hpp"
#include "compose/composition/local.hpp"
#include "compose/layout/node.hpp"

#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>

#include <string>

@class ComposeLayerAccessibility;
@class ComposeRoleView;

namespace compose::appkit {

/// The label and the hint of an Accessibility without a role. The nearest one wins.
inline Local<std::string> const accessibility_label{""};
inline Local<std::string> const accessibility_hint{""};

/// The part of a TextElement and of an ImageElement that VoiceOver sees. A layer is nothing for AppKit, so an object stands for it.
class LayerAccessibility {
public:
    virtual ~LayerAccessibility();

    std::string label; // replaces the text

    /// Without a description, VoiceOver ignores the element.
    std::string description() const { return label.empty() ? own_text() : label; }

    /// The object for a layer. `host` is the view that lists it.
    id object(CALayer *layer, NSView *host) const;

    virtual NSAccessibilityRole native_role() const = 0;

protected:
    virtual std::string own_text() const { return ""; }

private:
    mutable ComposeLayerAccessibility *object_ = nil;
};

/// The element of Accessibility without a role.
class AccessibilityElement : public layout::WrapperElement {
public:
    bool hidden = false;
};

/// What VoiceOver finds inside `element`, in the reading order. `host` is the view that lists it.
/// The views of AppKit do not know the layers, so each view with content asks this function.
NSArray *accessibility_children(layout::Element const &element, NSView *host, bool only_controls = false);

/// Gives a native control the label and the hint of the current node. Call it in update().
void name_native_view(NSView *view);

/// The front-most object at a point of the screen, or `object` itself.
id accessibility_hit(id object, NSPoint point);

/// Joins the texts and the labels inside `element`.
std::string accessibility_text(layout::Element const &element);

/// The MenuItem with the highlight inside `element`, or nil. The focus stays on the menu, and VoiceOver must follow the highlight.
id highlighted_item(layout::Element const &element);

/// True if `view` is a part of an element with a role, so VoiceOver must not see it.
bool is_in_role(NSView *view);

} // namespace compose::appkit

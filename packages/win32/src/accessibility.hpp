#pragma once

#include "visual.hpp"

#include "composi/layout/node.hpp"
#include "composi/ui/accessibility.hpp"

#include <uiautomation.h>

#include <string>
#include <vector>

/// UI Automation, which a screen reader such as Narrator uses. Windows sees only one window, so each part that a user
/// can read or use gets a provider. A provider can live longer than its element, and then each call fails.
namespace composi::ui {

/// The element of Accessibility without a role.
class AccessibilityElement : public layout::WrapperElement {
public:
    bool hidden = false;
};

/// The element of Accessibility with a role.
class RoleElement : public AccessibilityElement, public ContainerPart {
public:
    void set(Accessibility const &accessibility,
             bool is_enabled);

    /// The values from the modifier, with the label and the hint from outside.
    Accessibility values;
    std::string title; // the one of the LabeledContent around it
    bool enabled = true;

    std::string label() const;
};

/// What a screen reader finds inside `element`, in the reading order.
std::vector<Visual *> accessibility_children(layout::Element const &element);

/// Joins the texts and the labels inside `element`.
std::string accessibility_text(layout::Element const &element);

/// The provider of a whole window.
com_ptr<IRawElementProviderSimple> window_provider(WindowElement &window);
void disconnect_provider(IRawElementProviderSimple &provider);

/// The provider of the native window of a menu.
com_ptr<IRawElementProviderSimple> popup_provider(HWND popup);

/// The provider of a part of a window.
com_ptr<IRawElementProviderSimple> element_provider(Visual &visual);

/// Tells the screen reader about a new focus.
void report_focus(Visual &visual);

} // namespace composi::ui

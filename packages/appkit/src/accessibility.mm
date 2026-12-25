#include "accessibility.hpp"

#include "click.hpp"
#include "composi/ui/platform/locals.hpp"
#include "focus.hpp"
#include "pass_view.hpp"
#include "presentation.hpp"
#include "safe_area.hpp"
#include "scroll.hpp"
#include "text.hpp"
#include "text_input.hpp"
#include "visual.hpp"

#include "composi/composition/component.hpp"

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace composi::ui {

/// The element of Accessibility with a role.
class RoleElement : public AccessibilityElement, public Visual {
public:
    RoleElement();
    ~RoleElement() override;

    void set(Accessibility const &accessibility,
             bool is_enabled);

    /// The values from the modifier, with the label and the hint from outside.
    Accessibility values;
    std::string title; // the one of the LabeledContent around it
    bool enabled = true;

    std::string label() const;
    NSView *view() const override;
    CALayer *layer() const override;

private:
    ComposiRoleView *view_;
};

} // namespace composi::ui

@interface ComposiLayerAccessibility : NSAccessibilityElement
@property(nonatomic) composi::ui::LayerAccessibility const *element; // null after the element is gone
@property(nonatomic, weak) CALayer *layer;
@property(nonatomic, weak) NSView *host;
@end

@implementation ComposiLayerAccessibility

- (BOOL)isAccessibilityElement {
    return _element != nullptr;
}

- (NSAccessibilityRole)accessibilityRole {
    return _element != nullptr ? _element->native_role() : NSAccessibilityUnknownRole;
}

- (NSString *)text {
    return _element != nullptr ? composi::ui::native_string(_element->description()) : nil;
}

/// AppKit has the content of a text in its value, and the name of an image in its label.
- (id)accessibilityValue {
    return [self.accessibilityRole isEqualToString:NSAccessibilityStaticTextRole] ? [self text] : nil;
}

- (NSString *)accessibilityLabel {
    return [self.accessibilityRole isEqualToString:NSAccessibilityStaticTextRole] ? nil : [self text];
}

- (id)accessibilityParent {
    return _host != nil ? NSAccessibilityUnignoredAncestor(_host) : nil;
}

- (NSRect)accessibilityFrame {
    CALayer *layer = _layer;
    NSView *host = _host;
    if (layer == nil || host.window == nil) {
        return NSZeroRect;
    }
    NSRect const frame = [host.layer convertRect:layer.bounds fromLayer:layer];
    return [host.window convertRectToScreen:[host convertRect:frame toView:nil]];
}

@end

@interface ComposiRoleView : ComposiPassView
@property(nonatomic) composi::ui::RoleElement *element; // null after the element is gone
@property(nonatomic, readonly) BOOL isGroup;
@end

namespace composi::ui {
namespace {

ClickElement *find_click(layout::Element &element) {
    if (auto *click = dynamic_cast<ClickElement *>(&element)) {
        return click;
    }
    for (layout::Element *child : element.children()) {
        ClickElement *click = dynamic_cast<OverlayElement *>(child) == nullptr ? find_click(*child) : nullptr;
        if (click != nullptr) {
            return click;
        }
    }
    return nullptr;
}

NSView *find_focus_view(layout::Element const &element) {
    auto const *visual = dynamic_cast<Visual const *>(&element);
    if (visual != nullptr && visual->focus_view() != nil) {
        return visual->focus_view();
    }
    for (layout::Element const *child : element.children()) {
        if (dynamic_cast<OverlayElement const *>(child) == nullptr) {
            if (NSView *view = find_focus_view(*child)) {
                return view;
            }
        }
    }
    return nil;
}

NSAccessibilityRole native(Accessibility const &values) {
    switch (values.role.value_or(Role::Group)) {
    case Role::Group:
        return NSAccessibilityGroupRole;
    case Role::Text:
        return NSAccessibilityStaticTextRole;
    case Role::Heading:
        return @"AXHeading"; // the older versions of macOS know it, but their headers have no name for it
    case Role::Image:
        return NSAccessibilityImageRole;
    case Role::Button:
        return NSAccessibilityButtonRole;
    case Role::Link:
        return NSAccessibilityLinkRole;
    case Role::Toggle:
        return NSAccessibilityCheckBoxRole; // with the subrole of a switch
    case Role::RadioButton:
        return NSAccessibilityRadioButtonRole;
    case Role::Slider:
        return NSAccessibilitySliderRole;
    case Role::Stepper:
        return NSAccessibilityIncrementorRole;
    case Role::Splitter:
        return NSAccessibilitySplitterRole;
    case Role::Progress:
        return NSAccessibilityProgressIndicatorRole;
    case Role::Spinner:
        return NSAccessibilityBusyIndicatorRole;
    case Role::MenuButton:
        return values.value.empty() ? NSAccessibilityMenuButtonRole : NSAccessibilityPopUpButtonRole;
    case Role::MenuItem:
        return NSAccessibilityMenuItemRole;
    case Role::ListItem:
        return NSAccessibilityRowRole;
    }
    return NSAccessibilityGroupRole;
}

} // namespace
} // namespace composi::ui

@implementation ComposiRoleView

- (BOOL)isGroup {
    return _element != nullptr && _element->values.role == composi::ui::Role::Group;
}

- (BOOL)isAccessibilityElement {
    return _element != nullptr && !_element->hidden && !composi::ui::is_in_role(self);
}

- (BOOL)isAccessibilityEnabled {
    return _element != nullptr && _element->enabled;
}

- (NSAccessibilityRole)accessibilityRole {
    return _element != nullptr ? composi::ui::native(_element->values) : NSAccessibilityUnknownRole;
}

- (NSAccessibilitySubrole)accessibilitySubrole {
    return _element != nullptr && _element->values.role == composi::ui::Role::Toggle ? NSAccessibilitySwitchSubrole : nil;
}

- (NSString *)accessibilityRoleDescription {
    return NSAccessibilityRoleDescription(self.accessibilityRole, self.accessibilitySubrole);
}

- (BOOL)isText {
    return _element != nullptr && _element->values.role == composi::ui::Role::Text;
}

- (NSString *)accessibilityLabel {
    return _element != nullptr && ![self isText] ? composi::ui::native_string(_element->label()) : nil;
}

- (id)accessibilityValue {
    if (_element == nullptr) {
        return nil;
    }
    composi::ui::Accessibility const &values = _element->values;
    if (values.selected && (values.role == composi::ui::Role::Toggle || values.role == composi::ui::Role::RadioButton)) {
        return *values.selected ? @1 : @0;
    }
    if ([self isText] && values.value.empty()) {
        return composi::ui::native_string(_element->label());
    }
    return values.value.empty() ? nil : composi::ui::native_string(values.value);
}

- (NSString *)accessibilityHelp {
    return _element != nullptr && !_element->values.hint.empty() ? composi::ui::native_string(_element->values.hint) : nil;
}

- (BOOL)isAccessibilitySelected {
    return _element != nullptr && _element->values.selected.value_or(false);
}

- (BOOL)isAccessibilityExpanded {
    return _element != nullptr && _element->values.expanded.value_or(false);
}

- (NSArray *)accessibilityChildren {
    return self.isGroup ? composi::ui::accessibility_children(*_element, self) : @[];
}

- (id)accessibilityHitTest:(NSPoint)point {
    return composi::ui::accessibility_hit(self, point);
}

- (BOOL)isAccessibilityFocused {
    if (_element == nullptr) {
        return NO;
    }
    bool const highlighted = composi::ui::is_highlighted(*_element);
    return highlighted || (!self.isGroup && self.window != nil && composi::ui::FocusElement::is_in(self));
}

- (void)setAccessibilityFocused:(BOOL)focused {
    NSView *view = focused && _element != nullptr ? composi::ui::find_focus_view(*_element) : nil;
    if (view != nil) {
        [self.window makeFirstResponder:view];
    }
}

- (BOOL)accessibilityPerformPress {
    if (_element != nullptr && _element->values.on_press) {
        auto const action = _element->values.on_press; // a copy, because the action can replace the original
        if (_element->enabled) {
            action();
        }
        return _element != nullptr && _element->enabled;
    }
    composi::ui::ClickElement *click = _element != nullptr ? composi::ui::find_click(*_element) : nullptr;
    return click != nullptr && click->activate();
}

- (BOOL)step:(int)steps {
    if (_element == nullptr || !_element->enabled || !_element->values.on_step) {
        return NO;
    }
    auto const action = _element->values.on_step; // a copy, because the action can replace the original
    action(steps);
    return YES;
}

- (BOOL)accessibilityPerformIncrement {
    return [self step:1];
}

- (BOOL)accessibilityPerformDecrement {
    return [self step:-1];
}

/// VoiceOver offers only the actions that do something here.
- (BOOL)isAccessibilitySelectorAllowed:(SEL)selector {
    if (_element != nullptr) {
        if (selector == @selector(accessibilityPerformPress)) {
            return !self.isGroup && (_element->values.on_press || composi::ui::find_click(*_element) != nullptr);
        }
        if (selector == @selector(accessibilityPerformIncrement) || selector == @selector(accessibilityPerformDecrement)) {
            return static_cast<bool>(_element->values.on_step);
        }
        if (selector == @selector(isAccessibilityExpanded)) {
            return _element->values.expanded.has_value();
        }
    }
    return [super isAccessibilitySelectorAllowed:selector];
}

@end

namespace composi::ui {

LayerAccessibility::~LayerAccessibility() {
    object_.element = nullptr;
}

id LayerAccessibility::object(CALayer *layer,
                              NSView *host) const {
    if (object_ == nil) {
        object_ = [[ComposiLayerAccessibility alloc] init];
        object_.element = this;
    }
    object_.layer = layer;
    object_.host = host;
    return object_;
}

RoleElement::RoleElement()
    : view_([[ComposiRoleView alloc] initWithFrame:NSZeroRect]) {
    view_.element = this;
}

RoleElement::~RoleElement() {
    view_.element = nullptr;
    detach(view_);
}

NSView *RoleElement::view() const {
    return view_;
}
CALayer *RoleElement::layer() const {
    return view_.layer;
}

std::string RoleElement::label() const {
    if (!values.label.empty()) {
        return values.label;
    }
    // The texts in a group are elements too, and the text of a choice is its value.
    std::string const text = values.role == Role::Group || !values.value.empty() ? "" : accessibility_text(*this);
    return text.empty() ? title : text;
}

void RoleElement::set(Accessibility const &accessibility,
                      bool is_enabled) {
    bool const new_value = accessibility.value != values.value || accessibility.selected != values.selected || accessibility.expanded != values.expanded;
    values = accessibility;
    hidden = accessibility.hidden;
    enabled = is_enabled;
    if (!new_value || view_.window == nil) {
        return;
    }
    if (values.role != Role::MenuItem && values.role != Role::ListItem) {
        NSAccessibilityPostNotification(view_, NSAccessibilityValueChangedNotification);
    } else if (values.selected.value_or(false)) {
        NSAccessibilityPostNotification(view_, NSAccessibilityFocusedUIElementChangedNotification);
    }
}

namespace {

void collect(layout::Element const &element,
             NSView *host,
             bool only_controls,
             NSMutableArray *found);

void collect_children(layout::Element const &element,
                      NSView *host,
                      bool only_controls,
                      NSMutableArray *found) {
    auto const children = element.children();
    auto const *inset = dynamic_cast<SafeAreaInsetElement const *>(&element);
    if (inset != nullptr && inset->edge == Edge::Top && children.size() > 1) {
        collect(
           *children[1],
           host,
           only_controls,
           found); // the bar is above the list
        collect(
           *children[0],
           host,
           only_controls,
           found);
        return;
    }
    for (layout::Element const *child : children) {
        collect(
           *child,
           host,
           only_controls,
           found);
    }
}

void collect(layout::Element const &element,
             NSView *host,
             bool only_controls,
             NSMutableArray *found) {
    if (dynamic_cast<OverlayElement const *>(&element) != nullptr) {
        return; // the window lists it
    }
    if (auto const *accessibility = dynamic_cast<AccessibilityElement const *>(&element); accessibility != nullptr && accessibility->hidden) {
        return;
    }
    auto const *visual = dynamic_cast<Visual const *>(&element);
    if (auto const *layer = dynamic_cast<LayerAccessibility const *>(&element)) {
        if (!only_controls && !layer->description().empty()) {
            [found addObject:layer->object(visual->layer(), host)];
        }
        return;
    }
    bool const is_own = dynamic_cast<RoleElement const *>(&element) != nullptr || dynamic_cast<ClickElement const *>(&element) != nullptr;
    bool const is_scroll = dynamic_cast<ScrollElement const *>(&element) != nullptr && visual->view().isAccessibilityElement;
    if (is_own || is_scroll) {
        [found addObject:visual->view()];
        return;
    }
    if (dynamic_cast<TextInputElement const *>(&element) != nullptr || dynamic_cast<SelectableTextElement const *>(&element) != nullptr) {
        [found addObjectsFromArray:NSAccessibilityUnignoredChildrenForOnlyChild(visual->view())];
        return;
    }
    collect_children(
       element,
       host,
       only_controls,
       found);
}

void append_text(layout::Element const &element,
                 std::string &text) {
    if (auto const *accessibility = dynamic_cast<AccessibilityElement const *>(&element); accessibility != nullptr && accessibility->hidden) {
        return;
    }
    if (dynamic_cast<OverlayElement const *>(&element) != nullptr) {
        return;
    }
    if (auto const *layer = dynamic_cast<LayerAccessibility const *>(&element)) {
        if (std::string const part = layer->description(); !part.empty()) {
            text += (text.empty() ? "" : " ") + part;
        }
    }
    for (layout::Element const *child : element.children()) {
        append_text(*child, text);
    }
}

} // namespace

NSArray *accessibility_children(layout::Element const &element,
                                NSView *host,
                                bool only_controls) {
    NSMutableArray *found = [NSMutableArray array];
    collect_children(
       element,
       host,
       only_controls,
       found);
    return found;
}

void name_native_view(NSView *view) {
    std::string const &label = accessibility_label.current().empty() ? control_label.current() : accessibility_label.current();
    std::string const &hint = accessibility_hint.current();
    view.accessibilityLabel = label.empty() ? nil : native_string(label);
    view.accessibilityHelp = hint.empty() ? nil : native_string(hint);
    if ([view isKindOfClass:NSControl.class]) {
        // VoiceOver sees the cell, and AppKit does not copy the label to it.
        static_cast<NSControl *>(view).cell.accessibilityLabel = view.accessibilityLabel;
    }
}

id accessibility_hit(id object,
                     NSPoint point) {
    for (id child in [object accessibilityChildren].reverseObjectEnumerator) {
        if (NSPointInRect(point, [child accessibilityFrame])) {
            return accessibility_hit(child, point);
        }
    }
    return NSAccessibilityUnignoredAncestor(object);
}

std::string accessibility_text(layout::Element const &element) {
    std::string text;
    append_text(element, text);
    return text;
}

bool is_highlighted(RoleElement const &item) {
    return (item.values.role == Role::MenuItem || item.values.role == Role::ListItem) && item.values.selected.value_or(false);
}

id highlighted_item(layout::Element const &element) {
    auto const *item = dynamic_cast<RoleElement const *>(&element);
    if (item != nullptr && is_highlighted(*item)) {
        return item->view();
    }
    for (layout::Element const *child : element.children()) {
        if (id const found = dynamic_cast<OverlayElement const *>(child) == nullptr ? highlighted_item(*child) : nil) {
            return found;
        }
    }
    return nil;
}

bool is_in_role(NSView *view) {
    for (NSView *outer = view.superview; outer != nil; outer = outer.superview) {
        if ([outer isKindOfClass:ComposiRoleView.class] && !static_cast<ComposiRoleView *>(outer).isGroup) {
            return true;
        }
    }
    return false;
}

namespace {

struct HiddenNode : layout::WrapperNode {
    bool hidden;
    HiddenNode(NodePtr node,
               bool h)
        : WrapperNode(std::move(node)),
          hidden(h) {}
    std::unique_ptr<layout::Element> make_element() const override {
        return std::make_unique<AccessibilityElement>();
    }
    void update(layout::Element &element) const override {
        static_cast<AccessibilityElement &>(element).hidden = hidden;
    }
};

struct RoleNode : layout::WrapperNode {
    Accessibility values;
    RoleNode(NodePtr node,
             Accessibility v)
        : WrapperNode(std::move(node)),
          values(std::move(v)) {}
    std::unique_ptr<layout::Element> make_element() const override {
        return std::make_unique<RoleElement>();
    }
    void update(layout::Element &element) const override {
        Accessibility merged = values;
        if (merged.label.empty()) {
            merged.label = accessibility_label.current();
        }
        if (merged.hint.empty()) {
            merged.hint = accessibility_hint.current();
        }
        auto &role = static_cast<RoleElement &>(element);
        role.title = control_label.current();
        role.set(merged, !is_disabled.current());
    }
};

} // namespace

Chain operator|(Chain chain,
                Accessibility accessibility) {
    if (accessibility.role) {
        // A label from outside is for this element, and not for each part of it.
        Chain content = wrap_locals(
           std::move(chain),
           {accessibility_label.with(""), accessibility_hint.with("")});
        return Chain{std::make_shared<RoleNode>(
           std::move(content).release(),
           std::move(accessibility))};
    }
    std::vector<LocalValue> values;
    if (!accessibility.label.empty()) {
        values.push_back(accessibility_label.with(accessibility.label));
    }
    if (!accessibility.hint.empty()) {
        values.push_back(accessibility_hint.with(accessibility.hint));
    }
    Chain content = wrap_locals(std::move(chain), std::move(values));
    return Chain{std::make_shared<HiddenNode>(std::move(content).release(), accessibility.hidden)};
}

} // namespace composi::ui

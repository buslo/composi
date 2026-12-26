#include "accessibility.hpp"

#include "app.hpp"
#include "click.hpp"
#include "focus.hpp"
#include "image.hpp"
#include "popup.hpp"
#include "presentation.hpp"
#include "safe_area.hpp"
#include "text.hpp"
#include "text_input.hpp"
#include "window.hpp"

#include "composi/composition/component.hpp"
#include "composi/ui/platform/locals.hpp"
#include "composi/ui/platform/platform.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace composi::ui {
namespace {

layout::Element const &element_of(Visual const &visual) {
    return dynamic_cast<layout::Element const &>(visual);
}

bool is_hidden(layout::Element const &element) {
    auto const *accessibility = dynamic_cast<AccessibilityElement const *>(&element);
    return accessibility != nullptr && accessibility->hidden;
}

bool is_group(Visual const &visual) {
    auto const *role = dynamic_cast<RoleElement const *>(&visual);
    return dynamic_cast<OverlayElement const *>(&visual) != nullptr || (role != nullptr && role->values.role == Role::Group);
}

/// Finds the first element of a type below `element`, but not in an overlay.
template <class T>
T *find(layout::Element const &element) {
    if (auto const *found = dynamic_cast<T const *>(&element)) {
        return const_cast<T *>(found);
    }
    for (layout::Element const *child : element.children()) {
        T *found = dynamic_cast<OverlayElement const *>(child) == nullptr ? find<T>(*child) : nullptr;
        if (found != nullptr) {
            return found;
        }
    }
    return nullptr;
}

Visual *find_focusable(layout::Element const &element) {
    if (auto const *visual = dynamic_cast<Visual const *>(&element); visual != nullptr && visual->accepts_focus()) {
        return const_cast<Visual *>(visual);
    }
    for (layout::Element const *child : element.children()) {
        Visual *found = dynamic_cast<OverlayElement const *>(child) == nullptr ? find_focusable(*child) : nullptr;
        if (found != nullptr) {
            return found;
        }
    }
    return nullptr;
}

bool is_highlighted(RoleElement const &item) {
    return (item.values.role == Role::MenuItem || item.values.role == Role::ListItem) && item.values.selected.value_or(false);
}

/// The MenuItem or the ListItem with the highlight inside `element`, or null. The focus stays on the menu, and a screen reader must follow the highlight.
Visual *highlighted_item(layout::Element const &element) {
    auto const *item = dynamic_cast<RoleElement const *>(&element);
    if (item != nullptr && is_highlighted(*item)) {
        return const_cast<RoleElement *>(item);
    }
    for (layout::Element const *child : element.children()) {
        if (Visual *found = dynamic_cast<OverlayElement const *>(child) == nullptr ? highlighted_item(*child) : nullptr) {
            return found;
        }
    }
    return nullptr;
}

void collect(layout::Element const &element,
             std::vector<Visual *> &found);

void collect_children(layout::Element const &element,
                      std::vector<Visual *> &found) {
    auto const children = element.children();
    auto const *inset = dynamic_cast<SafeAreaInsetElement const *>(&element);
    if (inset != nullptr && inset->edge == Edge::Top && children.size() > 1) {
        collect(*children[1], found); // the bar is above the list
        collect(*children[0], found);
        return;
    }
    for (layout::Element const *child : children) {
        collect(*child, found);
    }
}

void collect(layout::Element const &element,
             std::vector<Visual *> &found) {
    if (dynamic_cast<OverlayElement const *>(&element) != nullptr || is_hidden(element)) {
        return; // the window lists an overlay
    }
    auto const *described = dynamic_cast<Described const *>(&element);
    bool const is_part = described != nullptr ? !described->description().empty()
                                              : dynamic_cast<RoleElement const *>(&element) != nullptr || dynamic_cast<ClickElement const *>(&element) != nullptr || dynamic_cast<TextBoxElement const *>(&element) != nullptr;
    if (is_part) {
        found.push_back(const_cast<Visual *>(dynamic_cast<Visual const *>(&element)));
    } else if (described == nullptr) {
        collect_children(element, found);
    }
}

void append_text(layout::Element const &element,
                 std::string &text) {
    if (is_hidden(element) || dynamic_cast<OverlayElement const *>(&element) != nullptr) {
        return;
    }
    if (auto const *described = dynamic_cast<Described const *>(&element)) {
        if (std::string const part = described->description(); !part.empty()) {
            text += (text.empty() ? "" : " ") + part;
        }
    }
    for (layout::Element const *child : element.children()) {
        append_text(*child, text);
    }
}

/// The parts of a window, or of its front overlay, because that one blocks everything behind it.
std::vector<Visual *> window_children(WindowElement const &window) {
    if (OverlayElement *overlay = OverlayElement::front(window)) {
        return {overlay};
    }
    return accessibility_children(window);
}

/// The part that lists this one, or null for the window.
Visual *group_around(Visual const &visual) {
    Visual *outer = visual.parent();
    while (outer != nullptr && !is_group(*outer)) {
        outer = outer->parent();
    }
    return outer;
}

/// The nearest part around `visual` that a screen reader sees.
Visual *part_around(Visual &visual) {
    std::vector<Visual *> const siblings = [&] {
        Visual *group = group_around(visual);
        return group != nullptr ? accessibility_children(element_of(*group)) : window_children(*visual.window());
    }();
    for (Visual *part = &visual; part != nullptr; part = part->parent()) {
        if (std::ranges::contains(siblings, part)) {
            return part;
        }
    }
    return nullptr;
}

struct Description {
    CONTROLTYPEID type = UIA_CustomControlTypeId;
    std::string name;
    std::string value;
    std::string help;
    bool enabled = true;
};

CONTROLTYPEID native(Role role) {
    switch (role) {
    case Role::Group:
        return UIA_GroupControlTypeId;
    case Role::Text:
    case Role::Heading: // with a level, see GetPropertyValue
        return UIA_TextControlTypeId;
    case Role::Image:
        return UIA_ImageControlTypeId;
    case Role::Button:
    case Role::Toggle: // a button that can toggle is a switch
        return UIA_ButtonControlTypeId;
    case Role::Link:
        return UIA_HyperlinkControlTypeId;
    case Role::RadioButton:
        return UIA_RadioButtonControlTypeId;
    case Role::Slider:
        return UIA_SliderControlTypeId;
    case Role::Stepper:
        return UIA_SpinnerControlTypeId;
    case Role::Splitter:
        return UIA_ThumbControlTypeId;
    case Role::Progress:
    case Role::Spinner:
        return UIA_ProgressBarControlTypeId;
    case Role::MenuButton:
        return UIA_ComboBoxControlTypeId;
    case Role::MenuItem:
        return UIA_MenuItemControlTypeId;
    case Role::ListItem:
        return UIA_ListItemControlTypeId;
    }
    return UIA_GroupControlTypeId;
}

Description describe(Visual const &visual) {
    if (auto const *role = dynamic_cast<RoleElement const *>(&visual)) {
        Accessibility const &values = role->values;
        bool const is_menu = values.role == Role::MenuButton && values.value.empty(); // without a choice, it is a button
        return {
            is_menu ? UIA_ButtonControlTypeId : native(*values.role),
            role->label(),
            values.value,
            values.hint,
            role->enabled,
        };
    }
    if (auto const *click = dynamic_cast<ClickElement const *>(&visual)) {
        std::string const text = click->label.empty() ? accessibility_text(*click) : click->label;
        return {
            UIA_ButtonControlTypeId,
            text.empty() ? click->title : text,
            "",
            click->hint,
            click->is_enabled(),
        };
    }
    if (auto const *box = dynamic_cast<TextBoxElement const *>(&visual)) {
        bool const is_static = box->kind() == TextBoxElement::Kind::Selectable;
        std::string const text = box->kind() == TextBoxElement::Kind::Secure ? "" : narrow(box->text());
        // Without a label, the placeholder says what the input is for.
        std::string const label = !box->label.empty() ? box->label : is_static ? text
                                                                               : narrow(box->placeholder());
        return {
            is_static ? UIA_TextControlTypeId : UIA_EditControlTypeId,
            label,
            text,
            box->hint,
            box->is_enabled(),
        };
    }
    if (auto const *described = dynamic_cast<Described const *>(&visual)) {
        return {
            dynamic_cast<ImageElement const *>(&visual) != nullptr ? UIA_ImageControlTypeId : UIA_TextControlTypeId,
            described->description(),
            "",
            "",
            true,
        };
    }
    return {
        dynamic_cast<OverlayElement const *>(&visual) != nullptr ? UIA_PaneControlTypeId : UIA_GroupControlTypeId,
        "",
        "",
        "",
        true,
    };
}

VARIANT variant(bool value) {
    VARIANT result{};
    result.vt = VT_BOOL;
    result.boolVal = value ? VARIANT_TRUE : VARIANT_FALSE;
    return result;
}
VARIANT variant(long value) {
    VARIANT result{};
    result.vt = VT_I4;
    result.lVal = value;
    return result;
}
VARIANT variant(std::string const &text) {
    VARIANT result{};
    if (!text.empty()) {
        result.vt = VT_BSTR;
        result.bstrVal = SysAllocString(wide(text).c_str());
    }
    return result;
}

/// The provider of a window, and the root of the others.
class WindowProvider : public winrt::implements<WindowProvider, IRawElementProviderSimple, IRawElementProviderFragment, IRawElementProviderFragmentRoot> {
public:
    explicit WindowProvider(WindowElement &window)
        : window_(&window) {}
    void disconnect() {
        window_ = nullptr;
    }

    HRESULT STDMETHODCALLTYPE get_ProviderOptions(ProviderOptions *options) noexcept override {
        *options = static_cast<ProviderOptions>(ProviderOptions_ServerSideProvider | ProviderOptions_UseComThreading);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetPatternProvider(PATTERNID,
                                                 IUnknown **provider) noexcept override {
        *provider = nullptr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetPropertyValue(PROPERTYID,
                                               VARIANT *value) noexcept override {
        *value = {}; // Windows knows the title and the rest
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_HostRawElementProvider(IRawElementProviderSimple **provider) noexcept override {
        *provider = nullptr;
        return window_ != nullptr ? UiaHostProviderFromHwnd(window_->handle(), provider) : UIA_E_ELEMENTNOTAVAILABLE;
    }
    HRESULT STDMETHODCALLTYPE Navigate(NavigateDirection direction,
                                       IRawElementProviderFragment **result) noexcept override;
    HRESULT STDMETHODCALLTYPE GetRuntimeId(SAFEARRAY **id) noexcept override {
        *id = nullptr; // from the window
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_BoundingRectangle(UiaRect *rect) noexcept override {
        *rect = {}; // the same
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetEmbeddedFragmentRoots(SAFEARRAY **roots) noexcept override {
        *roots = nullptr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetFocus() noexcept override {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_FragmentRoot(IRawElementProviderFragmentRoot **root) noexcept override {
        *root = this;
        AddRef();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE ElementProviderFromPoint(double x,
                                                       double y,
                                                       IRawElementProviderFragment **result) noexcept override;
    HRESULT STDMETHODCALLTYPE GetFocus(IRawElementProviderFragment **result) noexcept override;

private:
    WindowElement *window_;
};

class PartProvider : public winrt::implements<PartProvider, IRawElementProviderSimple, IRawElementProviderFragment, IInvokeProvider, IToggleProvider, IValueProvider, IExpandCollapseProvider, ISelectionItemProvider> {
public:
    explicit PartProvider(Visual &visual)
        : visual_(visual.weak()) {}

    static void return_part(Visual *visual,
                            IRawElementProviderFragment **result) {
        *result = visual != nullptr ? winrt::make<PartProvider>(*visual).as<IRawElementProviderFragment>().detach() : nullptr;
    }

    HRESULT STDMETHODCALLTYPE get_ProviderOptions(ProviderOptions *options) noexcept override {
        *options = static_cast<ProviderOptions>(ProviderOptions_ServerSideProvider | ProviderOptions_UseComThreading);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetPatternProvider(PATTERNID pattern,
                                                 IUnknown **provider) noexcept override {
        *provider = nullptr;
        Visual const *visual = get();
        if (visual == nullptr) {
            return UIA_E_ELEMENTNOTAVAILABLE;
        }
        auto const *role = dynamic_cast<RoleElement const *>(visual);
        bool const is_role_group = role != nullptr && role->values.role == Role::Group;
        bool has = false;
        if (pattern == UIA_InvokePatternId) {
            has = !is_role_group && find<ClickElement>(element_of(*visual)) != nullptr;
        } else if (pattern == UIA_TogglePatternId) {
            has = role != nullptr && role->values.role == Role::Toggle;
        } else if (pattern == UIA_SelectionItemPatternId) {
            has = role != nullptr && (role->values.role == Role::RadioButton || role->values.role == Role::ListItem);
        } else if (pattern == UIA_ExpandCollapsePatternId) {
            has = role != nullptr && role->values.expanded.has_value();
        } else if (pattern == UIA_ValuePatternId) {
            has = dynamic_cast<TextBoxElement const *>(visual) != nullptr || (role != nullptr && !role->values.value.empty());
        }
        if (has) {
            *provider = static_cast<IRawElementProviderSimple *>(this);
            AddRef();
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetPropertyValue(PROPERTYID property,
                                               VARIANT *value) noexcept override {
        *value = {};
        Visual const *visual = get();
        if (visual == nullptr) {
            return UIA_E_ELEMENTNOTAVAILABLE;
        }
        Description const description = describe(*visual);
        auto const *box = dynamic_cast<TextBoxElement const *>(visual);
        auto const *role = dynamic_cast<RoleElement const *>(visual);
        switch (property) {
        case UIA_ControlTypePropertyId:
            *value = variant(static_cast<long>(description.type));
            break;
        case UIA_NamePropertyId:
            *value = variant(description.name);
            break;
        case UIA_HelpTextPropertyId:
            *value = variant(description.help);
            break;
        case UIA_IsEnabledPropertyId:
            *value = variant(description.enabled);
            break;
        case UIA_IsKeyboardFocusablePropertyId:
            *value = variant(!is_group(*visual) && find_focusable(element_of(*visual)) != nullptr);
            break;
        case UIA_HasKeyboardFocusPropertyId:
            *value = variant(!is_group(*visual) && FocusElement::is_in(element_of(*visual)));
            break;
        case UIA_IsPasswordPropertyId:
            *value = variant(box != nullptr && box->kind() == TextBoxElement::Kind::Secure);
            break;
        case UIA_IsOffscreenPropertyId: {
            Size const size = visual->visible_rect().size;
            *value = variant(size.width <= 0 || size.height <= 0);
            break;
        }
        case UIA_HeadingLevelPropertyId:
            if (role != nullptr && role->values.role == Role::Heading) {
                *value = variant(static_cast<long>(HeadingLevel1));
            }
            break;
        case UIA_IsDialogPropertyId: {
            auto const *overlay = dynamic_cast<OverlayElement const *>(visual);
            *value = variant(overlay != nullptr && overlay->kind() == OverlayKind::Dialog);
            break;
        }
        default:
            break;
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_HostRawElementProvider(IRawElementProviderSimple **provider) noexcept override {
        *provider = nullptr;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE Navigate(NavigateDirection direction,
                                       IRawElementProviderFragment **result) noexcept override {
        *result = nullptr;
        Visual *visual = get();
        if (visual == nullptr) {
            return UIA_E_ELEMENTNOTAVAILABLE;
        }
        if (direction == NavigateDirection_FirstChild || direction == NavigateDirection_LastChild) {
            if (is_group(*visual)) {
                auto const children = accessibility_children(element_of(*visual));
                return_part(children.empty() ? nullptr : direction == NavigateDirection_FirstChild ? children.front()
                                                                                                   : children.back(),
                            result);
            }
            return S_OK;
        }
        Visual *group = group_around(*visual);
        if (direction == NavigateDirection_Parent) {
            if (group != nullptr) {
                return_part(group, result);
                return S_OK;
            }
            return window_provider(*visual->window())->QueryInterface(result);
        }
        auto const siblings = group != nullptr ? accessibility_children(element_of(*group)) : window_children(*visual->window());
        auto const self = std::ranges::find(siblings, visual);
        if (self == siblings.end()) {
            return S_OK;
        }
        if (direction == NavigateDirection_NextSibling) {
            return_part(self + 1 != siblings.end() ? self[1] : nullptr, result);
        } else {
            return_part(self != siblings.begin() ? self[-1] : nullptr, result);
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetRuntimeId(SAFEARRAY **id) noexcept override {
        *id = nullptr;
        auto const alive = visual_.lock();
        if (alive == nullptr) {
            return UIA_E_ELEMENTNOTAVAILABLE;
        }
        auto const address = reinterpret_cast<std::uintptr_t>(*alive);
        std::array<int, 3> const parts{
            UiaAppendRuntimeId,
            static_cast<int>(address & 0xFFFFFFFF),
            static_cast<int>(static_cast<std::uint64_t>(address) >> 32),
        };
        *id = SafeArrayCreateVector(
           VT_I4,
           0,
           static_cast<ULONG>(parts.size()));
        for (LONG i = 0; i < static_cast<LONG>(parts.size()); ++i) {
            int part = parts[static_cast<std::size_t>(i)];
            SafeArrayPutElement(
               *id,
               &i,
               &part);
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_BoundingRectangle(UiaRect *rect) noexcept override {
        *rect = {};
        Visual const *visual = get();
        if (visual == nullptr) {
            return UIA_E_ELEMENTNOTAVAILABLE;
        }
        Rect const visible = visual->visible_rect();
        Point const at = visual->window()->to_screen(visible.origin);
        *rect = {
            at.x,
            at.y,
            visible.size.width * visual->scale(),
            visible.size.height * visual->scale(),
        };
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetEmbeddedFragmentRoots(SAFEARRAY **roots) noexcept override {
        *roots = nullptr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetFocus() noexcept override {
        Visual const *visual = get();
        if (visual == nullptr) {
            return UIA_E_ELEMENTNOTAVAILABLE;
        }
        if (Visual *target = find_focusable(element_of(*visual))) {
            visual->window()->set_focus(target, true);
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_FragmentRoot(IRawElementProviderFragmentRoot **root) noexcept override {
        *root = nullptr;
        Visual const *visual = get();
        return visual != nullptr ? window_provider(*visual->window())->QueryInterface(root) : UIA_E_ELEMENTNOTAVAILABLE;
    }

    // The actions. Each one is the same as a click.
    HRESULT STDMETHODCALLTYPE Invoke() noexcept override {
        Visual const *visual = get();
        if (visual == nullptr) {
            return UIA_E_ELEMENTNOTAVAILABLE;
        }
        if (auto const *role = dynamic_cast<RoleElement const *>(visual); role != nullptr && role->values.on_press) {
            if (!role->enabled) {
                return UIA_E_ELEMENTNOTENABLED;
            }
            auto const action = role->values.on_press; // a copy, because the action can replace the original
            action();
            return S_OK;
        }
        ClickElement *click = find<ClickElement>(element_of(*visual));
        return click != nullptr && click->activate() ? S_OK : UIA_E_ELEMENTNOTENABLED;
    }
    HRESULT STDMETHODCALLTYPE Toggle() noexcept override {
        return Invoke();
    }
    HRESULT STDMETHODCALLTYPE get_ToggleState(ToggleState *state) noexcept override {
        *state = values().selected.value_or(false) ? ToggleState_On : ToggleState_Off;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Select() noexcept override {
        return Invoke();
    }
    HRESULT STDMETHODCALLTYPE AddToSelection() noexcept override {
        return Invoke();
    }
    HRESULT STDMETHODCALLTYPE RemoveFromSelection() noexcept override {
        return UIA_E_INVALIDOPERATION;
    }
    HRESULT STDMETHODCALLTYPE get_IsSelected(BOOL *selected) noexcept override {
        *selected = values().selected.value_or(false) ? TRUE : FALSE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_SelectionContainer(IRawElementProviderSimple **provider) noexcept override {
        *provider = nullptr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Expand() noexcept override {
        return values().expanded.value_or(false) ? S_OK : Invoke();
    }
    HRESULT STDMETHODCALLTYPE Collapse() noexcept override {
        Visual const *visual = get();
        if (visual != nullptr && values().expanded.value_or(false)) {
            OverlayElement::escape(*visual->window());
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_ExpandCollapseState(ExpandCollapseState *state) noexcept override {
        *state = values().expanded.value_or(false) ? ExpandCollapseState_Expanded : ExpandCollapseState_Collapsed;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetValue(LPCWSTR text) noexcept override {
        auto *box = dynamic_cast<TextBoxElement *>(get());
        if (box == nullptr || !box->is_enabled() || box->kind() == TextBoxElement::Kind::Selectable) {
            return UIA_E_ELEMENTNOTENABLED;
        }
        box->replace_text(text);
        box->changed();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_Value(BSTR *text) noexcept override {
        Visual const *visual = get();
        *text = SysAllocString(visual != nullptr ? wide(describe(*visual).value).c_str() : L"");
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_IsReadOnly(BOOL *read_only) noexcept override {
        auto const *box = dynamic_cast<TextBoxElement const *>(get());
        *read_only = box == nullptr || box->kind() == TextBoxElement::Kind::Selectable || !box->is_enabled() ? TRUE : FALSE;
        return S_OK;
    }

private:
    /// Null after the element is gone.
    Visual *get() const {
        auto const alive = visual_.lock();
        return alive != nullptr && (*alive)->window() != nullptr ? *alive : nullptr;
    }
    Accessibility values() const {
        auto const *role = dynamic_cast<RoleElement const *>(get());
        return role != nullptr ? role->values : Accessibility{};
    }

    std::weak_ptr<Visual *> visual_;
};

HRESULT WindowProvider::Navigate(NavigateDirection direction,
                                 IRawElementProviderFragment **result) noexcept {
    *result = nullptr;
    if (window_ == nullptr) {
        return UIA_E_ELEMENTNOTAVAILABLE;
    }
    if (direction == NavigateDirection_FirstChild || direction == NavigateDirection_LastChild) {
        auto const children = window_children(*window_);
        PartProvider::return_part(children.empty() ? nullptr : direction == NavigateDirection_FirstChild ? children.front()
                                                                                                         : children.back(),
                                  result);
    }
    return S_OK;
}

HRESULT WindowProvider::ElementProviderFromPoint(double x,
                                                 double y,
                                                 IRawElementProviderFragment **result) noexcept {
    *result = nullptr;
    if (window_ == nullptr) {
        return UIA_E_ELEMENTNOTAVAILABLE;
    }
    Point const at = window_->from_screen({static_cast<LONG>(x), static_cast<LONG>(y)});
    Visual *found = nullptr;
    auto children = window_children(*window_);
    while (!children.empty()) {
        auto const hit = std::ranges::find_if(
           children.rbegin(),
           children.rend(),
           [&](Visual const *child) {
               return contains(child->visible_rect(), at);
           });
        if (hit == children.rend()) {
            break;
        }
        found = *hit;
        children = is_group(*found) ? accessibility_children(element_of(*found)) : std::vector<Visual *>();
    }
    PartProvider::return_part(found, result);
    return S_OK;
}

HRESULT WindowProvider::GetFocus(IRawElementProviderFragment **result) noexcept {
    *result = nullptr;
    if (window_ == nullptr) {
        return UIA_E_ELEMENTNOTAVAILABLE;
    }
    if (Visual *focused = window_->focused()) {
        Visual *item = highlighted_item(element_of(*focused));
        PartProvider::return_part(item != nullptr ? item : part_around(*focused), result);
    }
    return S_OK;
}

/// The provider of the native window of a menu. A screen reader finds the menu in the window of the app, and this one only
/// leads to it from a place on the screen.
class PopupProvider : public winrt::implements<PopupProvider, IRawElementProviderSimple, IRawElementProviderFragment, IRawElementProviderFragmentRoot> {
public:
    explicit PopupProvider(HWND popup)
        : popup_(popup) {}

    HRESULT STDMETHODCALLTYPE get_ProviderOptions(ProviderOptions *options) noexcept override {
        *options = static_cast<ProviderOptions>(ProviderOptions_ServerSideProvider | ProviderOptions_UseComThreading);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetPatternProvider(PATTERNID,
                                                 IUnknown **provider) noexcept override {
        *provider = nullptr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetPropertyValue(PROPERTYID,
                                               VARIANT *value) noexcept override {
        *value = {};
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_HostRawElementProvider(IRawElementProviderSimple **provider) noexcept override {
        *provider = nullptr;
        return PopupWindow::owner_of(popup_) != nullptr ? UiaHostProviderFromHwnd(popup_, provider) : UIA_E_ELEMENTNOTAVAILABLE;
    }
    HRESULT STDMETHODCALLTYPE Navigate(NavigateDirection,
                                       IRawElementProviderFragment **result) noexcept override {
        *result = nullptr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetRuntimeId(SAFEARRAY **id) noexcept override {
        *id = nullptr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_BoundingRectangle(UiaRect *rect) noexcept override {
        *rect = {};
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetEmbeddedFragmentRoots(SAFEARRAY **roots) noexcept override {
        *roots = nullptr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetFocus() noexcept override {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_FragmentRoot(IRawElementProviderFragmentRoot **root) noexcept override {
        *root = this;
        AddRef();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE ElementProviderFromPoint(double x,
                                                       double y,
                                                       IRawElementProviderFragment **result) noexcept override {
        *result = nullptr;
        WindowElement *owner = PopupWindow::owner_of(popup_);
        return owner != nullptr ? window_provider(*owner).as<IRawElementProviderFragmentRoot>()->ElementProviderFromPoint(x, y, result) : UIA_E_ELEMENTNOTAVAILABLE;
    }
    HRESULT STDMETHODCALLTYPE GetFocus(IRawElementProviderFragment **result) noexcept override {
        *result = nullptr;
        return S_OK;
    }

private:
    HWND popup_;
};

void raise_changed(Visual &visual,
                   PROPERTYID property,
                   VARIANT old,
                   VARIANT now) {
    UiaRaiseAutomationPropertyChangedEvent(
       element_provider(visual).get(),
       property,
       old,
       now);
    VariantClear(&old);
    VariantClear(&now);
}

} // namespace

void RoleElement::set(Accessibility const &accessibility,
                      bool is_enabled) {
    Accessibility const old = std::exchange(values, accessibility);
    hidden = accessibility.hidden;
    enabled = is_enabled;
    if (window() == nullptr || UiaClientsAreListening() == FALSE) {
        return;
    }
    if (values.value != old.value) {
        raise_changed(
           *this,
           UIA_ValueValuePropertyId,
           variant(old.value),
           variant(values.value));
    }
    if (values.expanded != old.expanded && values.expanded) {
        auto const state = [](bool expanded) {
            return static_cast<long>(expanded ? ExpandCollapseState_Expanded : ExpandCollapseState_Collapsed);
        };
        raise_changed(
           *this,
           UIA_ExpandCollapseExpandCollapseStatePropertyId,
           variant(state(!*values.expanded)),
           variant(state(*values.expanded)));
    }
    if (values.selected != old.selected && values.selected) {
        if (values.role == Role::Toggle) {
            auto const state = [](bool on) {
                return static_cast<long>(on ? ToggleState_On : ToggleState_Off);
            };
            raise_changed(
               *this,
               UIA_ToggleToggleStatePropertyId,
               variant(state(!*values.selected)),
               variant(state(*values.selected)));
        } else if (is_highlighted(*this)) {
            UiaRaiseAutomationEvent(
               element_provider(*this).get(),
               UIA_AutomationFocusChangedEventId);
        } else if (*values.selected) {
            UiaRaiseAutomationEvent(
               element_provider(*this).get(),
               UIA_SelectionItem_ElementSelectedEventId);
        }
    }
}

std::string RoleElement::label() const {
    if (!values.label.empty()) {
        return values.label;
    }
    // The texts in a group are elements too, and the text of a choice is its value.
    std::string const text = values.role == Role::Group || !values.value.empty() ? "" : accessibility_text(*this);
    return text.empty() ? title : text;
}

std::vector<Visual *> accessibility_children(layout::Element const &element) {
    std::vector<Visual *> found;
    collect_children(element, found);
    return found;
}

std::string accessibility_text(layout::Element const &element) {
    std::string text;
    append_text(element, text);
    return text;
}

com_ptr<IRawElementProviderSimple> popup_provider(HWND popup) {
    return winrt::make<PopupProvider>(popup);
}

com_ptr<IRawElementProviderSimple> window_provider(WindowElement &window) {
    if (window.accessibility() == nullptr) {
        window.accessibility() = winrt::make<WindowProvider>(window);
    }
    return window.accessibility();
}

void disconnect_provider(IRawElementProviderSimple &provider) {
    static_cast<WindowProvider &>(provider).disconnect();
    UiaDisconnectProvider(&provider);
}

com_ptr<IRawElementProviderSimple> element_provider(Visual &visual) {
    return winrt::make<PartProvider>(visual);
}

void announce(std::string const &text,
              bool urgent) {
    App *app = App::current();
    if (app == nullptr || UiaClientsAreListening() == FALSE) {
        return;
    }
    auto const all = app->windows();
    auto const active = std::ranges::find(
       all,
       GetActiveWindow(),
       &WindowElement::handle);
    if (all.empty()) {
        return;
    }
    WindowElement &window = active != all.end() ? **active : *all.front();
    BSTR const words = SysAllocString(wide(text).c_str());
    BSTR const activity = SysAllocString(L"");
    UiaRaiseNotificationEvent(
       window_provider(window).get(),
       NotificationKind_Other,
       urgent ? NotificationProcessing_ImportantAll : NotificationProcessing_All,
       words,
       activity);
    SysFreeString(words);
    SysFreeString(activity);
}

void report_focus(Visual &visual) {
    if (visual.window() == nullptr || UiaClientsAreListening() == FALSE) {
        return;
    }
    if (Visual *part = part_around(visual)) {
        UiaRaiseAutomationEvent(element_provider(*part).get(), UIA_AutomationFocusChangedEventId);
    }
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

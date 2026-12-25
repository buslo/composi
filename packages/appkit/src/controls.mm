#include "composi/ui/controls.hpp"

#include "accessibility.hpp"
#include "composi/ui/platform/component.hpp"
#include "composi/ui/platform/locals.hpp"
#include "native_control.hpp"
#include "text.hpp"

#include "composi/composition/component.hpp"
#include "composi/layout/node.hpp"
#include "composi/ui/widgets.hpp"

#include <chrono>
#include <memory>
#include <string>
#include <utility>

namespace composi::ui {
namespace {

constexpr Color kLink{0.2, 0.5, 0.95};

/// Sets what each control takes from the elements around it.
void set_surroundings(NativeControlElement const &control) {
    name_native_view(control.view());
    control.set_enabled(!is_disabled.current());
}

struct DatePickerNode : LayoutNode {
    State<std::chrono::sys_seconds> state;
    std::chrono::sys_seconds value; // the committed value
    DatePickerOptions options;
    DatePickerNode(State<std::chrono::sys_seconds> s, DatePickerOptions o) : state(std::move(s)), value(*state), options(o) {}
    std::unique_ptr<Element> make_element() const override { return std::make_unique<DatePickerElement>(); }
    void update(Element &element) const override {
        auto &picker = static_cast<DatePickerElement &>(element);
        picker.set(state, value, options);
        set_surroundings(picker);
    }
};

} // namespace

Chain Link(std::string label, std::string url) {
    auto const open = [=] {
        if (NSURL *address = [NSURL URLWithString:native_string(url)]) {
            [NSWorkspace.sharedWorkspace openURL:address];
        } else {
            NSLog(@"composi: not a URL: %s", url.c_str());
        }
    };
    return Text(std::move(label)) | Foreground{kLink} | OnClick{open} | Accessibility{.role = Role::Link} | Cursor{CursorShape::Hand};
}

Chain DatePicker(State<std::chrono::sys_seconds> date, DatePickerOptions options) {
    return component([=] { BuildContext::emit(std::make_shared<DatePickerNode>(date, options)); });
}

} // namespace composi::ui

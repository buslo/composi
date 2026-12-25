#include "compose/ui/controls.hpp"

#include "accessibility.hpp"
#include "compose/ui/platform/component.hpp"
#include "compose/ui/platform/locals.hpp"
#include "compose/ui/platform/look.hpp"
#include "native_control.hpp"
#include "rows.hpp"
#include "text.hpp"

#include "compose/composition/component.hpp"
#include "compose/layout/node.hpp"
#include "compose/ui/widgets.hpp"

#include <chrono>
#include <memory>
#include <string>
#include <utility>

namespace compose::ui {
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
            NSLog(@"compose: not a URL: %s", url.c_str());
        }
    };
    return Text(std::move(label)) | Foreground{kLink} | OnClick{open} | Accessibility{.role = Role::Link} | Cursor{CursorShape::Hand};
}

Chain DatePicker(State<std::chrono::sys_seconds> date, DatePickerOptions options) {
    return component([=] { BuildContext::emit(std::make_shared<DatePickerNode>(date, options)); });
}

Chain Section(NodeBuilder content) { return Section(SectionOptions{}, std::move(content)); }
Chain Section(std::string header, NodeBuilder content) { return Section(SectionOptions{.header = std::move(header)}, std::move(content)); }
Chain Section(SectionOptions options, NodeBuilder content) {
    return Column({.spacing = 6, .align = Align::Start}, [=] {
        if (options.header.content()) {
            Row({.spacing = 8}, options.header.content()) | Font{.weight = Weight::Semibold} | Padding{RowsElement::kPaddingX, 0};
        }
        Chain rows = Column({.spacing = 2 * RowsElement::kPaddingY, .align = Align::Start}, [=] { ProvideLocal(in_section, true, content); });
        Chain{std::make_shared<RowsNode>(std::move(rows).release())} | Background{[] { Fill(RoundedRectangle{8}, kBoxGray); }};
        if (options.footer.content()) {
            Column({.spacing = 6, .align = Align::Start}, options.footer.content()) | Font{.size = 11} | Foreground{kTextGray} | Padding{RowsElement::kPaddingX, 0};
        }
    });
}

} // namespace compose::ui

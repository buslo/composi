#include "compose/appkit/controls.hpp"

#include "component.hpp"
#include "locals.hpp"
#include "look.hpp"
#include "native_control.hpp"
#include "platform.hpp"
#include "rows.hpp"
#include "text.hpp"

#include "compose/appkit/widgets.hpp"
#include "compose/composition/component.hpp"
#include "compose/layout/node.hpp"

#include <chrono>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace compose::appkit {
namespace {

constexpr Color kDestructive{0.92, 0.26, 0.21};
constexpr Color kLink{0.2, 0.5, 0.95};

/// Sets what each control takes from the elements around it.
void set_surroundings(NativeControlElement const &control) {
    control.set_label(control_label.current());
    control.set_enabled(!is_disabled.current());
}

template <NSProgressIndicatorStyle style>
struct ProgressNode : LayoutNode {
    std::optional<double> fraction;
    NSControlSize size;
    ProgressNode(std::optional<double> f, NSControlSize s) : fraction(f), size(s) {}
    std::unique_ptr<Element> make_element() const override { return std::make_unique<ProgressElement>(style); }
    void update(Element &element) const override {
        auto &progress = static_cast<ProgressElement &>(element);
        progress.set(fraction, size);
        progress.set_label(control_label.current());
    }
};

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

/// The value goes to the content in a component, because only that one can read the Disabled around it.
Chain operator|(Chain chain, Disabled disabled) {
    return component_around(std::move(chain), [=](NodePtr const &wrapped) {
        ProvideLocal(is_disabled, disabled.disabled || is_disabled.current(), [=] { BuildContext::emit(wrapped); });
    });
}

Chain button_around(Chain label, std::function<void()> on_click, ButtonStyle style) {
    Chain colored = style == ButtonStyle::Normal ? std::move(label) : std::move(label) | Foreground{style == ButtonStyle::Primary ? kWhite : kDestructive};
    Color const back = style == ButtonStyle::Primary ? accent_color() : kButtonGray;
    return std::move(colored) | Padding{12, 5} | Background{[=] { Fill(RoundedRectangle{6}, back); }} | OnClick{std::move(on_click)};
}

Chain Button(std::string label, std::function<void()> on_click, ButtonStyle style) { return button_around(Text(std::move(label)), std::move(on_click), style); }
Chain Button(NodeBuilder label, std::function<void()> on_click, ButtonStyle style) { return button_around(Row({.spacing = 6}, std::move(label)), std::move(on_click), style); }

Chain Link(std::string label, std::string url) {
    auto const open = [=] {
        if (NSURL *address = [NSURL URLWithString:native_string(url)]) {
            [NSWorkspace.sharedWorkspace openURL:address];
        } else {
            NSLog(@"compose: not a URL: %s", url.c_str());
        }
    };
    return Text(std::move(label)) | Foreground{kLink} | OnClick{open} | Cursor{CursorShape::Hand};
}

Chain Divider(Axis axis) {
    Frame const frame = axis == Axis::Horizontal ? Frame{.width = kInfinity, .height = 1} : Frame{.width = 1, .height = kInfinity};
    return Fill(Rectangle{}, kLineGray) | frame;
}

Chain Label(std::string title, std::string image_file) {
    return Row({.spacing = 6}, [=] {
        double const size = font_size.current() + 3; // about the height of a line
        Image(image_file, Fit::Contain) | Frame{.width = size, .height = size};
        Text(title);
    });
}

Chain Toggle(std::string label, State<bool> on) {
    return detail::labeled(std::move(label), [=] { Toggle(on); });
}

Chain detail::labeled(std::string label, std::function<void()> control) {
    return component([=] {
        if (in_section.current()) {
            LabeledContent(label, control);
            return;
        }
        Row({.spacing = 8}, [=] {
            Text(label);
            ProvideLocal(control_label, label, control);
        });
    });
}

Chain DatePicker(State<std::chrono::sys_seconds> date, DatePickerOptions options) {
    return component([=] { BuildContext::emit(std::make_shared<DatePickerNode>(date, options)); });
}

Chain ProgressView(std::optional<double> fraction) { return Chain{std::make_shared<ProgressNode<NSProgressIndicatorStyleBar>>(fraction, NSControlSizeRegular)}; }

Chain Spinner(SpinnerSize size) {
    return Chain{std::make_shared<ProgressNode<NSProgressIndicatorStyleSpinning>>(std::nullopt, size == SpinnerSize::Small ? NSControlSizeSmall : NSControlSizeRegular)};
}

Chain LabeledContent(std::string title, NodeBuilder content) {
    return Row({.spacing = 8}, [=] {
        Text(title);
        Spacer();
        ProvideLocal(control_label, title, [=] { ProvideLocal(align_right, true, content); });
    });
}

Chain LabeledContent(std::string title, std::string value) {
    return LabeledContent(std::move(title), [=] { Text(value) | Foreground{kTextGray}; });
}

Chain GroupBox(NodeBuilder content) { return GroupBox("", std::move(content)); }
Chain GroupBox(std::string title, NodeBuilder content) {
    return Column({.spacing = 6, .align = Align::Start}, [=] {
        if (!title.empty()) {
            Text(title) | Font{.weight = Weight::Semibold} | Padding{12, 0};
        }
        Column({.spacing = 8, .align = Align::Start}, content) | Padding{12} | Background{[] { Fill(RoundedRectangle{8}, kBoxGray); }};
    });
}

SectionPart::SectionPart(std::string text) {
    if (!text.empty()) {
        content_ = [text = std::move(text)] { Text(text); };
    }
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

Chain Form(NodeBuilder content) {
    return Column({.spacing = 20, .align = Align::Start}, std::move(content)) | Padding{20} | Frame{.width = kInfinity};
}

} // namespace compose::appkit

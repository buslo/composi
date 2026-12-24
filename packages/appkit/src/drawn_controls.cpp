// Toggle, Slider, Stepper, Picker, ProgressView, and Spinner, from our own elements only.
// TODO: the controls do not animate a change of their value.
#include "component.hpp"
#include "drawn_controls.hpp"
#include "locals.hpp"
#include "look.hpp"
#include "motion.hpp"
#include "platform.hpp"

#include "compose/appkit/widgets.hpp"
#include "compose/layout/node.hpp"
#include "compose/reactive/state.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <functional>
#include <memory>
#include <numbers>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace compose::appkit {
namespace {

constexpr double kKnob = 18;
constexpr double kTrack = 4;
constexpr double kBar = 6;
constexpr int kSpokes = 8;

/// Places the three children of a slider: the track, its filled part, and the knob.
class SliderElement : public Element {
public:
    double fraction = 0;

protected:
    Size pick_size(Proposal proposal) override { return {proposal.width.value_or(160), kKnob}; }
    void place_children(Proposal, Size size) override {
        double const knob = fraction * std::max(0.0, size.width - kKnob);
        double const top = (size.height - kTrack) / 2;
        children()[0]->place({0, top}, Size{size.width, kTrack});
        children()[1]->place({0, top}, Size{knob + kKnob / 2, kTrack});
        children()[2]->place({knob, 0}, Size{kKnob, kKnob});
    }
};

struct SliderNode : LayoutNode {
    double fraction;
    explicit SliderNode(double f) : fraction(f) {}
    NodeList build_content() const override {
        return collect_nodes([] {
            Fill(Capsule{}, kLineGray);
            Fill(Capsule{}, accent_color());
            Fill(Circle{}, kWhite, Border{{0, 0, 0, 0.15}});
        });
    }
    std::unique_ptr<Element> make_element() const override { return std::make_unique<SliderElement>(); }
    void update(Element &element) const override { static_cast<SliderElement &>(element).fraction = fraction; }
};

/// Places the two children of a progress bar: the track, and its filled part.
class BarElement : public Element {
public:
    double fraction = 0;

protected:
    Size pick_size(Proposal proposal) override { return {proposal.width.value_or(160), kBar}; }
    void place_children(Proposal, Size size) override {
        children()[0]->place({}, size);
        children()[1]->place({}, Size{size.width * fraction, size.height});
    }
};

struct BarNode : LayoutNode {
    std::optional<double> fraction;
    explicit BarNode(std::optional<double> f) : fraction(f) {}
    NodeList build_content() const override {
        return collect_nodes([this] {
            Fill(Rectangle{}, kLineGray);
            Chain filled = Fill(Capsule{}, accent_color());
            if (!fraction) {
                std::move(filled) | Slide{};
            }
        });
    }
    std::unique_ptr<Element> make_element() const override { return std::make_unique<BarElement>(); }
    void update(Element &element) const override {
        static_cast<BarElement &>(element).fraction = fraction ? std::clamp(*fraction, 0.0, 1.0) : 0.4; // the length of the part that moves
    }
};

/// One spoke of a spinner: a line with round ends, from near the center to the edge.
Path spoke(int index) {
    return {[=](Outline &line, Size size) {
        double const angle = 2 * std::numbers::pi * index / kSpokes;
        double const half = size.width / 20; // of the thickness
        double const start = size.width * 0.27;
        double const end = size.width / 2 - half;
        double const curve = half * 4 / 3; // makes the ends round
        auto const at = [=](double along, double across) {
            return Point{size.width / 2 + along * std::cos(angle) - across * std::sin(angle),
                         size.height / 2 + along * std::sin(angle) + across * std::cos(angle)};
        };
        line.move_to(at(start, -half))
            .line_to(at(end, -half))
            .curve_to(at(end + curve, -half), at(end + curve, half), at(end, half))
            .line_to(at(start, half))
            .curve_to(at(start - curve, half), at(start - curve, -half), at(start, -half))
            .close();
    }};
}

/// The nearest value that the options allow.
double allowed(double value, SliderOptions const &options) {
    if (options.step && *options.step > 0) {
        value = options.min + std::round((value - options.min) / *options.step) * *options.step;
    }
    return std::max(options.min, std::min(value, options.max));
}

std::string percent(double fraction) { return std::format("{:.0f} %", fraction * 100); }

/// Returns 1 for the keys that go up, -1 for the ones that go down, and 0 for the others.
int direction(KeyPress const &press) {
    return press.key == kRightKey || press.key == kUpKey ? 1 : press.key == kLeftKey || press.key == kDownKey ? -1
                                                                                                              : 0;
}

Chain segments(std::vector<std::string> const &labels, std::optional<std::size_t> selected, std::function<void(std::size_t)> const &select) {
    Chain row = Row([=] {
        for (std::size_t i = 0; i < labels.size(); ++i) {
            bool const on = selected == std::optional(i);
            Chain label = Text(labels[i]) | MaxLines{1};
            (on ? std::move(label) | Foreground{kWhite} : std::move(label)) | Padding{12, 4} | Background{[=] {
                if (on) {
                    Fill(RoundedRectangle{6}, accent_color());
                }
            }} | OnClick{[=] { select(i); }} | Accessibility{.role = Role::RadioButton, .selected = on};
        }
    }) | Background{[] { Fill(RoundedRectangle{6}, kButtonGray); }} | Accessibility{.role = Role::Group};
    return control_keys(std::move(row), KeyFocus::Inside, [=](KeyPress const &press) {
        int const step = press.key == kRightKey ? 1 : press.key == kLeftKey ? -1 : 0;
        if (step == 0 || labels.empty()) {
            return false;
        }
        int const last = static_cast<int>(labels.size()) - 1;
        select(static_cast<std::size_t>(std::clamp(static_cast<int>(selected.value_or(0)) + step, 0, last)));
        return true;
    });
}

} // namespace

Chain Chevron(Direction direction) {
    Path const path{[=](Outline &line, Size size) {
        double const w = size.width;
        double const h = size.height;
        switch (direction) {
        case Direction::Up:
            line.move_to({0, h}).line_to({w / 2, 0}).line_to({w, h});
            break;
        case Direction::Down:
            line.move_to({0, 0}).line_to({w / 2, h}).line_to({w, 0});
            break;
        case Direction::Right:
            line.move_to({0, 0}).line_to({w, h / 2}).line_to({0, h});
            break;
        }
    }};
    Frame const frame = direction == Direction::Right ? Frame{.width = 4, .height = 8} : Frame{.width = 8, .height = 4};
    return Fill(path, Color{0, 0, 0, 0}, Border{{0.6, 0.6, 0.6}, 1.5}) | frame;
}

Chain Toggle(State<bool> on) {
    return component([=] {
        bool const is_on = *on;
        Box({is_on ? Align::End : Align::Start, Align::Center}, [=] {
            Fill(Capsule{}, is_on ? accent_color() : kLineGray);
            Fill(Circle{}, kWhite, Border{{0, 0, 0, 0.1}}) | Frame{18, 18} | Padding{2, 0};
        }) | Frame{38, 22}
           | OnClick{[=] { on = !*on; }}
           | Accessibility{.role = Role::Toggle, .selected = is_on};
    });
}

Chain Slider(State<double> value, SliderOptions options) {
    return component([=] {
        double const range = options.max - options.min;
        double const fraction = range > 0 ? std::clamp((*value - options.min) / range, 0.0, 1.0) : 0;
        Chain slider = Chain{std::make_shared<SliderNode>(fraction)} | OnDrag{[=](Drag const &drag) {
            double const space = std::max(1.0, drag.size.width - kKnob);
            value = allowed(options.min + std::clamp((drag.at.x - kKnob / 2) / space, 0.0, 1.0) * range, options);
        }} | Opacity{is_disabled.current() ? 0.4 : 1};
        auto const change = [=](int steps) { value = allowed(*value + steps * options.step.value_or(range / 20), options); };
        control_keys(std::move(slider), KeyFocus::Control, [=](KeyPress const &press) {
            int const steps = direction(press);
            if (steps != 0) {
                change(steps);
            }
            return steps != 0;
        }) | Accessibility{.role = Role::Slider, .value = options.step ? std::format("{:g}", *value) : percent(fraction), .on_step = change};
    });
}

Chain Stepper(State<double> value, StepperOptions options) {
    return component([=] {
        double const now = *value;
        auto const change = [=](int steps) { value = std::max(options.min, std::min(*value + steps * options.step, options.max)); };
        auto const half = [=](Direction arrow, int steps, bool at_end) {
            Chevron(arrow) | Frame{20, 12} | OnClick{[=] { change(steps); }} | Disabled{at_end};
        };
        Chain halves = Column([=] {
            half(Direction::Up, 1, now >= options.max);
            half(Direction::Down, -1, now <= options.min);
        }) | Background{[] { Fill(RoundedRectangle{6}, kButtonGray); }};
        control_keys(std::move(halves), KeyFocus::Inside, [=](KeyPress const &press) {
            int const steps = press.key == kUpKey ? 1 : press.key == kDownKey ? -1 : 0;
            if (steps != 0) {
                change(steps);
            }
            return steps != 0;
        }) | Accessibility{.role = Role::Stepper, .value = std::format("{:g}", now), .on_step = change};
    });
}

Chain ProgressView(std::optional<double> fraction) {
    return Chain{std::make_shared<BarNode>(fraction)} | Clip{Capsule{}} | Accessibility{.role = Role::Progress, .value = fraction ? percent(std::clamp(*fraction, 0.0, 1.0)) : ""};
}

Chain Spinner(SpinnerSize size) {
    double const side = size == SpinnerSize::Small ? 16 : 32;
    return Box([] {
        for (int i = 0; i < kSpokes; ++i) {
            Fill(spoke(i), Color{0.5, 0.5, 0.5, 0.2 + 0.8 * i / (kSpokes - 1)}); // the last spoke is the front of the turn
        }
    }) | Frame{side, side} | Turn{kSpokes} | Accessibility{.role = Role::Spinner};
}

Chain detail::picker(std::vector<std::string> labels, std::function<std::optional<std::size_t>()> selected, std::function<void(std::size_t)> select, PickerOptions options) {
    if (options.style == PickerStyle::Menu) {
        return picker_menu(std::move(labels), std::move(selected), std::move(select));
    }
    return component([=] { segments(labels, selected(), select); });
}

} // namespace compose::appkit

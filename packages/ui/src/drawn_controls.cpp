// Slider, Stepper, Picker, ProgressView, and Spinner, from our own elements only.
#include "drawn_controls.hpp"
#include "composi/ui/platform/component.hpp"
#include "composi/ui/platform/locals.hpp"
#include "composi/ui/platform/look.hpp"
#include "composi/ui/platform/motion.hpp"
#include "composi/ui/platform/platform.hpp"

#include "composi/composition/component.hpp"
#include "composi/layout/node.hpp"
#include "composi/reactive/effect.hpp"
#include "composi/reactive/remember.hpp"
#include "composi/reactive/state.hpp"
#include "composi/ui/widgets.hpp"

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

namespace composi::ui {
namespace {

constexpr double kKnob = 18;
constexpr double kTrack = 4;
constexpr double kBar = 6;
constexpr double kMoving = 0.4; // the length of a bar without a value
constexpr int kSpokes = 8;

/// Places the track, the filled part, and the knob of a slider. A progress bar is the same without a knob.
class PartsElement : public Element {
public:
    double fraction = 0;
    std::shared_ptr<double> knob_width; // the drag needs it, or null

protected:
    Size pick_size(Proposal proposal) override {
        double const width = proposal.width.value_or(160);
        return {width, std::max(track_height(width), knob_size().height)};
    }
    void place_children(Proposal,
                        Size size) override {
        Size const knob = knob_size();
        double const left = fraction * std::max(0.0, size.width - knob.width);
        double const height = track_height(size.width);
        double const top = (size.height - height) / 2;
        children()[0]->place({0, top}, Size{size.width, height});
        children()[1]->place({0, top}, Size{left + knob.width / 2, height});
        if (children().size() > 2) {
            children()[2]->place({left, (size.height - knob.height) / 2}, {});
        }
        if (knob_width) {
            *knob_width = knob.width;
        }
    }

private:
    double track_height(double width) {
        return children()[0]->measure({width, std::nullopt}).height;
    }
    Size knob_size() {
        return children().size() > 2 ? children()[2]->measure({}) : Size{};
    }
};

struct PartsNode : LayoutNode {
    NodeBuilder parts; // declares two or three elements
    double fraction;
    std::shared_ptr<double> knob_width;
    PartsNode(NodeBuilder p,
              double f,
              std::shared_ptr<double> k = nullptr)
        : parts(std::move(p)),
          fraction(f),
          knob_width(std::move(k)) {}
    NodeList build_content() const override {
        return parts.build();
    }
    std::unique_ptr<Element> make_element() const override {
        return std::make_unique<PartsElement>();
    }
    void update(Element &element) const override {
        auto &placed = static_cast<PartsElement &>(element);
        placed.fraction = fraction;
        placed.knob_width = knob_width;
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
           .curve_to(
              at(end + curve, -half),
              at(end + curve, half),
              at(end, half))
           .line_to(at(start, half))
           .curve_to(
              at(start - curve, half),
              at(start - curve, -half),
              at(start, -half))
           .close();
    }};
}

/// The nearest value that the options allow.
double allowed(double value,
               SliderOptions const &options) {
    if (options.step && *options.step > 0) {
        value = options.min + std::round((value - options.min) / *options.step) * *options.step;
    }
    return std::max(options.min, std::min(value, options.max));
}

std::string percent(double fraction) {
    return std::format("{:.0f} %", fraction * 100);
}

/// Returns 1 for the keys that go up, -1 for the ones that go down, and 0 for the others.
int direction(KeyPress const &press) {
    return press.key == kRightKey || press.key == kUpKey ? 1 : press.key == kLeftKey || press.key == kDownKey ? -1
                                                                                                              : 0;
}

/// All the choices in the window, with the look of `style`.
Chain choices(PickerStyle const &style,
              std::vector<std::string> const &labels,
              std::optional<std::size_t> selected,
              std::function<void(std::size_t)> const &select) {
    auto const choice = [=](std::size_t i, NodeBuilder content) {
        return Box(std::move(content))
               | OnClick{[=] {
                     select(i);
                 }}
               | Accessibility{
                   .role = Role::RadioButton,
                   .label = i < labels.size() ? labels[i] : "",
                   .selected = selected == std::optional(i),
               };
    };
    Chain all = draw_control<PickerStyleConfiguration>(
                   style,
                   {
                       .labels = labels,
                       .selected_index = selected,
                       .is_enabled = !is_disabled.current(),
                       .choice = choice,
                   })
                | Accessibility{.role = Role::Group};
    return control_keys(
       std::move(all),
       KeyFocus::Inside,
       [=](KeyPress const &press) {
           // The choices can be side by side or below each other. The next one is on the right or below.
           int const step = press.key == kRightKey || press.key == kDownKey ? 1 : press.key == kLeftKey || press.key == kUpKey ? -1
                                                                                                                               : 0;
           if (step == 0 || labels.empty()) {
               return false;
           }
           int const last = static_cast<int>(labels.size()) - 1;
           select(static_cast<std::size_t>(std::clamp(
              static_cast<int>(selected.value_or(0)) + step,
              0,
              last)));
           return true;
       });
}

} // namespace

SliderStyle const SliderStyle::Normal{[](SliderStyleConfiguration const &configuration) {
    configuration.place_parts({
        .track = [] {
            Fill(Capsule{}, kLineGray) | Frame{.height = kTrack};
        },
        .filled = [] {
            Fill(Capsule{}, accent_color());
        },
        .knob = [] {
            Fill(
               Circle{},
               kWhite,
               Border{{0, 0, 0, 0.15}})
               | Frame{kKnob, kKnob};
        },
    }) | fade(false, configuration.is_enabled);
}};

/// detail::picker() makes a Menu() for this one, because its choices are not in the window.
PickerStyle const PickerStyle::Menu{[](PickerStyleConfiguration const &) {}};

void segment(std::function<Chain()> const &label,
             bool on) {
    Chain text = label() | MaxLines{1};
    (on ? std::move(text) | Foreground{kWhite} : std::move(text))
       | Padding{
           12,
           4,
       }
       | Background{[=] {
             Color color = accent_color();
             color.alpha = on ? color.alpha : 0; // always there, so that it can fade
             Fill(RoundedRectangle{6}, color);
         }}
       | Animated{on, {.duration = 0.15}};
}

PickerStyle const PickerStyle::Segments{[](PickerStyleConfiguration const &configuration) {
    Row([=] {
        for (std::size_t i = 0; i < configuration.labels.size(); ++i) {
            bool const on = configuration.selected_index == std::optional(i);
            configuration.choice(i, [=] {
                segment(
                   [=] {
                       return Text(configuration.labels[i]);
                   },
                   on);
            });
        }
    }) | Background{[] {
        Fill(RoundedRectangle{6}, kButtonGray);
    }};
}};

ProgressViewStyle const ProgressViewStyle::Bar{[](ProgressViewStyleConfiguration const &configuration) {
    configuration.place_parts({
        .track = [] {
            Fill(Rectangle{}, kLineGray) | Frame{.height = kBar};
        },
        .filled = [] {
            Fill(Capsule{}, accent_color());
        },
        .shape = Capsule{},
    });
}};

namespace {

// After the styles, because each one copies its default.
Local<SliderStyle> const slider_style{SliderStyle::Normal};
Local<PickerStyle> const picker_style{PickerStyle::Menu};
Local<ProgressViewStyle> const progress_view_style{ProgressViewStyle::Bar};

} // namespace

Chain operator|(Chain chain,
                SliderStyle style) {
    return wrap_locals(std::move(chain), {slider_style.with(std::move(style))});
}
Chain operator|(Chain chain,
                PickerStyle style) {
    return wrap_locals(std::move(chain), {picker_style.with(std::move(style))});
}
Chain operator|(Chain chain,
                ProgressViewStyle style) {
    return wrap_locals(std::move(chain), {progress_view_style.with(std::move(style))});
}

Chain Slider(State<double> value,
             SliderOptions options) {
    return component([=] {
        double const range = options.max - options.min;
        double const fraction = range > 0 ? std::clamp((*value - options.min) / range, 0.0, 1.0) : 0;
        bool const enabled = !is_disabled.current();
        State<bool> const dragging{false};
        Effect(enabled, [=] {
            if (!enabled) {
                dragging = false; // the drag stops without an end
            }
        });
        std::shared_ptr<double> const knob = remember([] {
            return std::make_shared<double>(0);
        });
        auto const place_parts = [=](SliderParts parts) {
            NodeBuilder const content = [parts = std::move(parts)] {
                Box(parts.track);
                Box(parts.filled);
                Box(parts.knob);
            };
            return Chain{std::make_shared<PartsNode>(
                      content,
                      fraction,
                      knob)}
                   | OnDrag{[=](Drag const &drag) {
                         dragging = drag.phase != DragPhase::End;
                         double const space = std::max(1.0, drag.size.width - *knob);
                         value = allowed(
                            options.min + std::clamp((drag.at.x - *knob / 2) / space, 0.0, 1.0) * range,
                            options);
                     }};
        };
        Chain slider = draw_control<SliderStyleConfiguration>(
           slider_style.current(),
           {
               .fraction = fraction,
               .is_dragging = *dragging && enabled,
               .is_enabled = enabled,
               .place_parts = place_parts,
           });
        auto const change = [=](int steps) {
            value = allowed(*value + steps * options.step.value_or(range / 20), options);
        };
        control_keys(
           std::move(slider),
           KeyFocus::Control,
           [=](KeyPress const &press) {
               int const steps = direction(press);
               if (steps != 0) {
                   change(steps);
               }
               return steps != 0;
           })
           | Accessibility{
               .role = Role::Slider,
               .value = options.step ? std::format("{:g}", *value) : percent(fraction),
               .on_step = change,
           };
    });
}

Chain Stepper(State<double> value,
              StepperOptions options) {
    return component([=] {
        double const now = *value;
        auto const change = [=](int steps) {
            value = std::max(options.min, std::min(*value + steps * options.step, options.max));
        };
        auto const half = [=](Direction arrow,
                              int steps,
                              bool at_end) {
            Chevron(arrow)
               | Frame{20, 12}
               | OnClick{[=] {
                     change(steps);
                 }}
               | Disabled{at_end};
        };
        Chain halves = Column([=] {
                           half(
                              Direction::Up,
                              1,
                              now >= options.max);
                           half(
                              Direction::Down,
                              -1,
                              now <= options.min);
                       })
                       | Background{[] {
                             Fill(RoundedRectangle{6}, kButtonGray);
                         }};
        control_keys(
           std::move(halves),
           KeyFocus::Inside,
           [=](KeyPress const &press) {
               int const steps = press.key == kUpKey ? 1 : press.key == kDownKey ? -1
                                                                                 : 0;
               if (steps != 0) {
                   change(steps);
               }
               return steps != 0;
           })
           | Accessibility{
               .role = Role::Stepper,
               .value = std::format("{:g}", now),
               .on_step = change,
           };
    });
}

Chain ProgressView(std::optional<double> value) {
    return component([=] {
        std::optional<double> const fraction = value ? std::optional(std::clamp(*value, 0.0, 1.0)) : std::nullopt;
        auto const place_parts = [=](ProgressViewParts parts) {
            NodeBuilder const content = [=] {
                Box(parts.track);
                Chain filled = Box(parts.filled);
                if (!fraction) {
                    std::move(filled) | Slide{};
                }
            };
            return Chain{std::make_shared<PartsNode>(
                      content,
                      fraction.value_or(kMoving))}
                   | Clip{parts.shape};
        };
        draw_control<ProgressViewStyleConfiguration>(
           progress_view_style.current(),
           {
               .fraction = fraction,
               .place_parts = place_parts,
           })
           | Accessibility{
               .role = Role::Progress,
               .value = fraction ? percent(*fraction) : "",
           };
    });
}

Chain Spinner(SpinnerSize size) {
    double const side = size == SpinnerSize::Small ? 16 : 32;
    return Box([] {
               for (int i = 0; i < kSpokes; ++i) {
                   Fill(spoke(i), Color{
                                      0.5,
                                      0.5,
                                      0.5,
                                      0.2 + 0.8 * i / (kSpokes - 1),
                                  }); // the last spoke is the front of the turn
               }
           })
           | Frame{side, side}
           | Turn{kSpokes}
           | Accessibility{.role = Role::Spinner};
}

Chain detail::picker(std::vector<std::string> labels,
                     std::function<std::optional<std::size_t>()> selected,
                     std::function<void(std::size_t)> select) {
    return component([=] {
        PickerStyle const &style = picker_style.current();
        if (style.identity() == PickerStyle::Menu.identity()) {
            picker_menu(
               labels,
               selected,
               select);
        } else {
            choices(
               style,
               labels,
               selected(),
               select);
        }
    });
}

} // namespace composi::ui

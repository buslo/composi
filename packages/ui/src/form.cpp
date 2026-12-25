// The elements of a form that need only the layout, Text, and Fill.
#include "composi/ui/platform/component.hpp"
#include "composi/ui/platform/locals.hpp"
#include "composi/ui/platform/look.hpp"

#include "composi/composition/component.hpp"
#include "composi/ui/widgets.hpp"

#include <functional>
#include <string>
#include <utility>

namespace composi::ui {

/// The value goes to the content in a component, because only that one can read the Disabled around it.
Chain operator|(Chain chain,
                Disabled disabled) {
    return component_around(std::move(chain), [=](NodePtr const &wrapped) {
        ProvideLocal(
           is_disabled,
           disabled.disabled || is_disabled.current(),
           [=] {
               BuildContext::emit(wrapped);
           });
    });
}

Chain Divider(Axis axis) {
    Frame const frame = axis == Axis::Horizontal ? Frame{.width = kInfinity, .height = 1} : Frame{.width = 1, .height = kInfinity};
    return Fill(Rectangle{}, kLineGray) | frame;
}

Chain Label(std::string title,
            std::string image_file) {
    return Row({.spacing = 6}, [=] {
        double const size = font_size.current() + 3; // about the height of a line
        Image(image_file, Fit::Contain) | Frame{
            .width = size,
            .height = size,
        };
        Text(title);
    });
}

Chain Toggle(std::string label,
             State<bool> on) {
    return detail::labeled(std::move(label), [=] {
        Toggle(on);
    });
}

Chain detail::labeled(std::string label,
                      std::function<void()> control) {
    return component([=] {
        if (in_section.current()) {
            LabeledContent(label, control);
            return;
        }
        Row({.spacing = 8}, [=] {
            Text(label);
            ProvideLocal(
               control_label,
               label,
               control);
        });
    });
}

Chain LabeledContent(std::string title,
                     NodeBuilder content) {
    return Row({.spacing = 8}, [=] {
        Text(title);
        Spacer();
        ProvideLocal(
           control_label,
           title,
           [=] {
               ProvideLocal(
                  align_right,
                  true,
                  content);
           });
    });
}

Chain LabeledContent(std::string title,
                     std::string value) {
    return LabeledContent(std::move(title), [=] {
        Text(value) | Foreground{kTextGray};
    });
}

Chain GroupBox(NodeBuilder content) {
    return GroupBox("", std::move(content));
}
Chain GroupBox(std::string title,
               NodeBuilder content) {
    return Column(
       {
           .spacing = 6,
           .align = Align::Start,
       },
       [=] {
           if (!title.empty()) {
               Text(title)
                  | Font{.weight = Weight::Semibold}
                  | Padding{12, 0};
           }
           Column(
              {
                  .spacing = 8,
                  .align = Align::Start,
              },
              content)
              | Padding{12}
              | Background{[] {
                    Fill(RoundedRectangle{8}, kBoxGray);
                }};
       });
}

TextOrContent::TextOrContent(std::string text)
    : text_(std::move(text)) {
    if (!text_.empty()) {
        content_ = [text = text_] {
            Text(text);
        };
    }
}

Chain Form(NodeBuilder content) {
    return Column(
              {
                  .spacing = 20,
                  .align = Align::Start,
              },
              std::move(content))
           | Padding{20}
           | Frame{.width = kInfinity};
}

} // namespace composi::ui

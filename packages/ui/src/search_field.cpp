#include "composi/ui/search_field.hpp"

#include "composi/ui/platform/component.hpp"
#include "composi/ui/platform/locals.hpp"
#include "composi/ui/platform/look.hpp"
#include "composi/ui/widgets.hpp"
#include "icons.hpp"

#include "composi/reactive/state.hpp"

#include <string>
#include <utility>

namespace composi::ui {

SearchFieldStyle const SearchFieldStyle::Rounded{[](SearchFieldStyleConfiguration const &configuration) {
    Row({.spacing = 6}, [=] {
        icon(Icon::Search, 13) | Foreground{kTextGray};
        configuration.input();
        if (configuration.has_text) {
            configuration.clear_button([] {
                icon(Icon::Close, 12) | Foreground{kTextGray};
            });
        }
    }) | Padding{8, 5}
       | Background{[] {
             Fill(RoundedRectangle{7}, kBoxGray);
         }}
       | fade(false, configuration.is_enabled);
}};

namespace {

Local<SearchFieldStyle> const search_field_style{SearchFieldStyle::Rounded}; // after the style, because it copies it

} // namespace

Chain operator|(Chain chain,
                SearchFieldStyle style) {
    return wrap_locals(std::move(chain), {search_field_style.with(std::move(style))});
}

Chain SearchField(State<std::string> text,
                  SearchFieldOptions options) {
    return component([=] {
        State focused{false};
        bool const has_focus = *focused;
        auto const clear_button = [=](NodeBuilder content) {
            Chain button = Box(std::move(content))
                           | OnClick{[=] {
                                 text = "";
                                 focused = true;
                             }}
                           | Accessibility{
                               .role = Role::Button,
                               .label = "Clear the search",
                           };
            // Without the focus, Escape is not for this field.
            return has_focus ? std::move(button) | Shortcut{
                                   .key = kEscapeKey,
                                   .command = false,
                               }
                             : std::move(button);
        };
        // The part behind the field takes a click next to the text, and the keys.
        auto const target = [=] {
            Chain area = Box([] {})
                         | Frame{kInfinity, kInfinity}
                         | OnClick{[=] {
                               focused = true;
                           }}
                         | Accessibility{.hidden = true};
            if (options.shortcut) {
                std::move(area) | Shortcut{*options.shortcut};
            }
        };
        draw_control<SearchFieldStyleConfiguration>(
           search_field_style.current(),
           {
               .input = [=] {
                   return TextField(
                             text,
                             {
                                 .placeholder = options.placeholder,
                                 .on_submit = options.on_submit,
                             })
                          | Focused{focused};
               },
               .clear_button = clear_button,
               .has_text = !(*text).empty(),
               .is_focused = has_focus,
               .is_enabled = !is_disabled.current(),
           })
           | Background{target};
    });
}

} // namespace composi::ui

#include "composi/ui/draft.hpp"

#include "composi/ui/platform/component.hpp"
#include "composi/ui/platform/locals.hpp"
#include "composi/ui/platform/look.hpp"
#include "composi/ui/widgets.hpp"

#include <exception>
#include <string>
#include <utility>

namespace composi::ui {
namespace {

constexpr Color kErrorRed{0.88, 0.26, 0.24}; // visible on a light and on a dark window

} // namespace

std::string detail::text_of(std::exception_ptr const &error) {
    try {
        std::rethrow_exception(error);
    } catch (std::exception const &known) {
        return known.what();
    } catch (...) {
        return "Unknown error";
    }
}

DraftFieldStyle const DraftFieldStyle::Below{[](DraftFieldStyleConfiguration const &configuration) {
    Align const side = align_right.current() ? Align::End : Align::Start; // the same as the text of the input
    Column({.spacing = 3, .align = side}, [=] {
        configuration.input();
        if (!configuration.error.empty()) {
            Text(configuration.error) | Font{.size = 11} | Foreground{kErrorRed};
        }
    });
}};

namespace {

Local<DraftFieldStyle> const draft_field_style{DraftFieldStyle::Below}; // after the style, because it copies it

} // namespace

Chain operator|(Chain chain, DraftFieldStyle style) { return wrap_locals(std::move(chain), {draft_field_style.with(std::move(style))}); }

Chain operator|(Chain chain, DraftField field) {
    return component_around(std::move(chain), [=](NodePtr const &wrapped) {
        std::string const error = field.error();
        Focused const focused{field.focus.read, field.focus.write};
        draw_control<DraftFieldStyleConfiguration>(draft_field_style.current(), {
                                                                                    .input = [=] { return Chain{wrapped} | Accessibility{.hint = error} | focused; },
                                                                                    .error = error,
                                                                                    .is_changed = field.is_changed(),
                                                                                    .is_enabled = !is_disabled.current(),
                                                                                });
    });
}

} // namespace composi::ui

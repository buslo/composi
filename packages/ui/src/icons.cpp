// The icons of our own controls. The shapes are from Lucide 1.96.0 (https://lucide.dev), see licenses/lucide.txt.
#include "icons.hpp"

#include "composi/ui/platform/look.hpp"

#include "composi/ui/widgets.hpp"

#include <format>
#include <string>
#include <string_view>
#include <utility>

namespace composi::ui {
namespace {

char const *shape(Icon icon) {
    switch (icon) {
    case Icon::Alert:
        return R"(<circle cx="12" cy="12" r="10"/><path d="M12 8v4"/><path d="M12 16h.01"/>)";
    case Icon::Calendar:
        return R"(<path d="M8 2v3"/><path d="M16 2v3"/><rect x="3" y="3" width="18" height="18" rx="2"/><path d="M3 9h18"/>)";
    case Icon::Check:
        return R"(<path d="M20 6 9 17l-5-5"/>)";
    case Icon::ChevronLeft:
        return R"(<path d="m15 18-6-6 6-6"/>)";
    case Icon::ChevronRight:
        return R"(<path d="m9 18 6-6-6-6"/>)";
    case Icon::Clock:
        return R"(<circle cx="12" cy="12" r="10"/><path d="M12 6v6l4 2"/>)";
    case Icon::Close:
        return R"(<path d="M18 6 6 18"/><path d="m6 6 12 12"/>)";
    case Icon::Minus:
        return R"(<path d="M5 12h14"/>)";
    case Icon::More:
        return R"(<circle cx="12" cy="12" r="1"/><circle cx="19" cy="12" r="1"/><circle cx="5" cy="12" r="1"/>)";
    case Icon::Plus:
        return R"(<path d="M5 12h14"/><path d="M12 5v14"/>)";
    case Icon::Search:
        return R"(<path d="m21 21-4.34-4.34"/><circle cx="11" cy="11" r="8"/>)";
    }
    return "";
}

/// `box` is the visible part of the 24 x 24 units of an icon.
Chain draw(std::string_view shape,
           std::string_view box,
           double width,
           double height) {
    std::string source = std::format(
       R"(<svg xmlns="http://www.w3.org/2000/svg" width="{}" height="{}" viewBox="{}" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">{}</svg>)",
       width,
       height,
       box,
       shape);
    return Image(std::move(source)) | Frame{width, height};
}

} // namespace

Chain icon(Icon icon,
           double size) {
    return draw(
       shape(icon),
       "0 0 24 24",
       size,
       size);
}

/// Without the empty space around it, because it is next to a text.
Chain Chevron(Direction direction) {
    auto const arrow = [=] {
        switch (direction) {
        case Direction::Up:
            return draw(
               R"(<path d="m18 15-6-6-6 6"/>)",
               "4.5 7.5 15 9",
               10,
               6);
        case Direction::Down:
            return draw(
               R"(<path d="m6 9 6 6 6-6"/>)",
               "4.5 7.5 15 9",
               10,
               6);
        case Direction::Right:
            break;
        }
        return draw(
           shape(Icon::ChevronRight),
           "7.5 4.5 9 15",
           6,
           10);
    };
    return arrow() | Foreground{{0.6, 0.6, 0.6}};
}

} // namespace composi::ui

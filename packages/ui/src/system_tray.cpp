// An icon in the menu bar or in the taskbar, with a window and a menu.
#include "composi/ui/system_tray.hpp"

#include "composi/ui/platform/component.hpp"
#include "composi/ui/platform/menu_bar.hpp"
#include "composi/ui/platform/system_tray.hpp"

#include "composi/layout/element.hpp"
#include "composi/reactive/remember.hpp"
#include "composi/reactive/state.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

namespace composi::ui {
namespace {

using layout::Point;
using layout::Proposal;
using layout::Rect;
using layout::Size;

constexpr double kMargin = 8; // between the panel and a side of the screen
constexpr double kGap = 1;    // between the panel and the menu bar or the taskbar, as for a menu of macOS

} // namespace

Chain SystemTray(SystemTrayOptions options,
                 NodeBuilder content) {
    return component([options = std::move(options), content = std::move(content)] {
        State<bool> const own{false};
        State<bool> const menu_open{false};
        auto const anchor = remember([] {
            return std::make_shared<TrayAnchor>();
        });
        State<bool> const open = options.open ? *options.open : own;
        bool const has_menu = static_cast<bool>(options.menu);
        bool const has_content = static_cast<bool>(content);
        bool const shows_content = has_content && *open;

        tray_icon(
           anchor,
           options,
           [=](bool is_secondary) {
               bool const wants_menu = has_menu && (is_secondary || !has_content);
               if (menu_open.peek()) {
                   menu_open = false; // also for a left click, as in macOS
               } else if (wants_menu) {
                   open = false;
                   menu_open = true;
               } else if (has_content) {
                   open = !open.peek();
               }
           },
           shows_content || *menu_open);
        if (shows_content) {
            tray_panel(
               TrayPanelKind::Content,
               anchor,
               [=] {
                   open = false;
               },
               content);
        }
        if (*menu_open) {
            auto const close = [=] {
                menu_open = false;
            };
            tray_panel(
               TrayPanelKind::Menu,
               anchor,
               close,
               [=, menu = options.menu] {
                   menu_panel(
                      menu,
                      close,
                      {});
               });
        }
    });
}

Size tray_panel_size(layout::Element const &window,
                     Size space) {
    Size const most{
        std::max(0.0, space.width - 2 * kMargin),
        std::max(0.0, space.height - 2 * kMargin),
    };
    auto const measure = [&](Proposal const &offer) {
        Size size;
        for (layout::Element *child : window.children()) {
            Size const one = child->measure(offer);
            size = {std::max(size.width, one.width), std::max(size.height, one.height)};
        }
        return size;
    };
    Proposal offer;
    if (measure(offer).width > most.width) {
        offer.width = most.width;
    }
    if (measure(offer).height > most.height) {
        offer.height = most.height; // the width is first, because the height of a text depends on it
    }
    Size const picked = measure(offer);
    // A window has a whole number of points, and a text breaks if it gets less than its width.
    return {
        std::ceil(std::min(picked.width, most.width)),
        std::ceil(std::min(picked.height, most.height)),
    };
}

Point tray_panel_place(TrayPanelKind kind,
                       Rect const &icon,
                       Size size,
                       Rect const &space) {
    auto const inside = [](double at,
                           double length,
                           double start,
                           double all,
                           double margin) {
        return std::max(start + margin, std::min(at, start + all - margin - length));
    };
    double const center = std::round(icon.origin.x + (icon.size.width - size.width) / 2);
    return {
        inside(
           kind == TrayPanelKind::Menu ? icon.origin.x : center,
           size.width,
           space.origin.x,
           space.size.width,
           kMargin),
        inside(
           icon.origin.y + icon.size.height + kGap,
           size.height,
           space.origin.y,
           space.size.height,
           kGap),
    };
}

} // namespace composi::ui

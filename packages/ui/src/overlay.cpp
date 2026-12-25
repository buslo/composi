// The look and the place of a panel, for a popover, a dialog, and a menu.
#include "composi/ui/platform/overlay.hpp"

#include "composi/ui/platform/locals.hpp"

#include "composi/composition/component.hpp"
#include "composi/ui/widgets.hpp"

#include <algorithm>
#include <memory>
#include <optional>
#include <utility>

namespace composi::ui {
namespace {

constexpr double kMargin = 8; // between a panel and the edge of its space
constexpr double kGap = 6;    // between a popover and its anchor
constexpr double kMenuGap = 2;

/// The side that makes the text of the app easy to read. The theme of the app can be light while the system is dark.
/// Without a Foreground, the text and the panel both follow the system.
std::optional<Appearance> panel_appearance() {
    std::optional<ColorStyle> const &style = foreground.current();
    if (!style) {
        return std::nullopt;
    }
    Color const color = style->current();
    double const brightness = 0.299 * color.red + 0.587 * color.green + 0.114 * color.blue;
    return brightness > 0.5 ? Appearance::Dark : Appearance::Light;
}

} // namespace

NodeList overlay_panel(OverlayKind kind,
                       NodeBuilder const &content) {
    double const radius = kind == OverlayKind::Dialog ? 14 : kind == OverlayKind::Popover ? 10
                                                                                          : 8;
    MaterialKind const look = kind == OverlayKind::Dialog ? MaterialKind::Sheet : kind == OverlayKind::Popover ? MaterialKind::Popover
                                                                                                               : MaterialKind::Menu;
    Chain panel = Box([content] {
                      // The content is not a part of the row or of the control around the anchor.
                      auto inside = std::make_shared<ComponentNode>(
                         content.body(),
                         content.identity());
                      inside->locals = {
                          control_label.with(""),
                          align_right.with(false),
                          in_section.with(false),
                          is_disabled.with(false),
                          accessibility_label.with(""),
                          accessibility_hint.with(""),
                      };
                      BuildContext::emit(std::move(inside));
                  })
                  | Background{[=] {
                        Fill(
                           RoundedRectangle{radius},
                           Material{
                               look,
                               Blend::WithinWindow,
                               panel_appearance(),
                           },
                           Border{{0.5, 0.5, 0.5, 0.3}});
                    }}
                  | Shadow{
                      .color = {0, 0, 0, 0.35},
                      .radius = 16,
                      .offset = {0, 6},
                  };
    return {std::move(panel).release()};
}

void place_panel(OverlayKind kind,
                 Element &panel,
                 Rect const &anchor,
                 Size size) {
    bool const is_menu = kind == OverlayKind::Menu || kind == OverlayKind::SubMenu;
    Size const space{
        std::max(0.0, size.width - 2 * kMargin),
        std::max(0.0, size.height - 2 * kMargin),
    };
    Proposal offer;
    double const ideal = panel.measure(offer).width;
    if (is_menu) {
        offer.width = std::min(std::max(ideal, anchor.size.width), space.width); // so that all rows have the same width
    } else if (ideal > space.width) {
        offer.width = space.width;
    }
    if (panel.measure(offer).height > space.height) {
        offer.height = space.height; // the width is first, because the height of a text depends on it
    }
    Size const picked = panel.measure(offer);
    Point at{(size.width - picked.width) / 2, (size.height - picked.height) / 2};
    if (kind != OverlayKind::Dialog) {
        double const gap = is_menu ? kMenuGap : kGap;
        double const bottom = anchor.origin.y + anchor.size.height;
        double const below = size.height - kMargin - bottom - gap;
        double const above = anchor.origin.y - gap - kMargin;
        bool const flip = picked.height > below && above > below;
        at.y = flip ? anchor.origin.y - gap - picked.height : bottom + gap;
        at.x = kind == OverlayKind::Popover ? anchor.origin.x + (anchor.size.width - picked.width) / 2 : anchor.origin.x;
        if (kind == OverlayKind::SubMenu) {
            double const right = anchor.origin.x + anchor.size.width + gap;
            bool const fits = right + picked.width <= size.width - kMargin;
            at = {fits ? right : anchor.origin.x - gap - picked.width, anchor.origin.y - 4}; // the padding of the panel
        }
        at.x = std::max(kMargin, std::min(at.x, size.width - kMargin - picked.width));
        at.y = std::max(kMargin, std::min(at.y, size.height - kMargin - picked.height));
    }
    panel.place(at, offer);
}

} // namespace composi::ui

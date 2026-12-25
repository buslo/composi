#include "components/title_bar.hpp"

#include "assets.hpp"
#include "components/icon_button.hpp"
#include "style.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

#include <algorithm>

namespace notes {

Component const title_bar([](Notebook book) {
    bool const dark = book.is_dark();
    bool const hidden = *book.sidebar_hidden;
    WindowMetrics const &metrics = window_metrics.current();
    double const buttons = metrics.buttons.width_at(Align::Start);

    WindowDragBox([=] {
        Row({.spacing = 6}, [=] {
            if (metrics.width_tier != SizeTier::Compact) { // a narrow window has no sidebar
                icon_button(
                   assets::icons::panel_left,
                   hidden ? "Show the sidebar" : "Hide the sidebar",
                   false,
                   [=] {
                       book.sidebar_hidden = !hidden;
                   });
            }
            Text("Notebook")
               | Font{.weight = Weight::Semibold};
            Spacer();
            icon_button(
               dark ? assets::icons::sun : assets::icons::moon,
               dark ? "Light theme" : "Dark theme",
               false,
               [=] {
                   book.theme = dark ? Appearance::Light : Appearance::Dark;
               });
        }) | Padding{
            std::max(20.0, buttons),
            0,
            12,
            0,
        };
    }) | Frame{.height = 44}
       | Background{background::desk};
});

} // namespace notes

#include "components/title_bar.hpp"

#include "assets.hpp"
#include "components/icon_button.hpp"
#include "style.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

#include <algorithm>

namespace notes {

Component const title_bar([](Notebook book) {
    bool const dark = *book.dark;
    double const buttons = window_metrics.current().buttons.width_at(Align::Start);

    WindowDragBox([=] {
        Row([=] {
            Text("Notebook")
               | Font{.weight = Weight::Semibold};
            Spacer();
            icon_button(dark ? assets::icons::sun : assets::icons::moon, dark ? "Light theme" : "Dark theme", false, [=] { book.dark = !dark; });
        }) | Padding{std::max(20.0, buttons), 0, 12, 0};
    }) | Frame{.height = 44}
       | Background{background::desk};
});

} // namespace notes

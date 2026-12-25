#include "components/icon_button.hpp"

#include "components/icon.hpp"
#include "theme.hpp"

#include "compose/appkit/widgets.hpp"

#include "compose/composition/component.hpp"
#include "compose/reactive/state.hpp"

#include <functional>
#include <string>

namespace mail {

Component const icon_button([](char const *file, std::string label, bool active, std::function<void()> action) {
    State hovered{false};

    icon(file, 17)
       | Foreground{active ? foreground::accent : foreground::muted}
       | Frame{32, 30}
       | Background{[=] {
             if (active || *hovered) {
                 Fill(RoundedRectangle{8}, active ? background::selected : background::hovered);
             }
         }}
       | OnClick{action}
       | Hovered{hovered}
       | Accessibility{.role = Role::Button, .label = label}
       | Tooltip{label};
});

} // namespace mail

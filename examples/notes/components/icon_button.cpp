#include "components/icon_button.hpp"

#include "style.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"

#include <functional>
#include <string>

namespace notes {

Component const icon_button([](char const *file,
                               std::string label,
                               bool active,
                               std::function<void()> action) {
    State hovered{false};

    Image(file, Fit::Contain)
       | Frame{17, 17}
       | Foreground{active ? foreground::star : foreground::muted}
       | Frame{32, 30}
       | Background{[=] {
             if (*hovered) {
                 Fill(RoundedRectangle{8}, background::hovered);
             }
         }}
       | OnClick{action}
       | Hovered{hovered}
       | Accessibility{
           .role = Role::Button,
           .label = label,
           .selected = active,
       }
       | Tooltip{label};
});

} // namespace notes

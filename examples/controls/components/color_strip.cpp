#include "components/color_strip.hpp"

#include "styles.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"

#include <algorithm>
#include <cmath>

namespace controls {

Component const color_strip([](State<double> hue) {
    State focused{false};

    Row([=] {
        for (int i = 0; i < 12; ++i) {
            double const place = i / 11.0;
            bool const selected = std::lround(*hue * 11) == i;
            Fill(Rectangle{}, Color{
                                  place,
                                  0.45,
                                  1 - place,
                                  selected ? 1 : 0.35,
                              });
        }
    })
       | Frame{
           .width = 180,
           .height = 20,
       }
       | Clip{RoundedRectangle{5}}
       | Overlay{[=] {
             if (*focused) {
                 Fill(
                    RoundedRectangle{5},
                    kClear,
                    Border{kFocus, 2});
             }
         }}
       | OnDrag{[=](Drag const &drag) {
             hue = std::clamp(
                drag.at.x / drag.size.width,
                0.0,
                1.0);
         }}
       | OnKey{[=](KeyPress const &press) {
             int const step = press.key == kRightKey ? 1 : press.key == kLeftKey ? -1
                                                                                 : 0;
             hue = std::clamp(
                *hue + step / 11.0,
                0.0,
                1.0);
             return step != 0;
         }}
       | Focused{focused};
});

} // namespace controls

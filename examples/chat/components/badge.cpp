#include "components/badge.hpp"

#include "theme.hpp"

#include "compose/appkit/widgets.hpp"

#include "compose/composition/component.hpp"

#include <string>

namespace chat {

Component const badge([](int count) {
    Text(count > 99 ? "99+" : std::to_string(count))
       | Font{.size = 11, .weight = Weight::Bold}
       | Foreground{kWhite}
       | Padding{6, 1}
       | Background{[] {
             Fill(Capsule{}, kRed);
         }};
});

} // namespace chat

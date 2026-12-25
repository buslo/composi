#include "components/avatar.hpp"

#include "theme.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

#include <cstddef>
#include <string>

namespace mail {

Component const avatar([](std::string name,
                          double size) {
    std::size_t sum = 0;
    for (char const c : name) {
        sum += static_cast<unsigned char>(c);
    }
    Text(name.substr(0, 1))
       | Font{
           .size = size * 0.45,
           .weight = Weight::Semibold,
       }
       | Foreground{kWhite}
       | Frame{size, size}
       | Background{[=] {
             Fill(RoundedRectangle{size * 0.3}, kAvatarColors[sum % kAvatarColors.size()]);
         }};
});

} // namespace mail

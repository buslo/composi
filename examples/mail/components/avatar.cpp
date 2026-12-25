#include "components/avatar.hpp"

#include "theme.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

#include <array>
#include <cstddef>
#include <string>

namespace mail {

Component const avatar([](std::string name,
                          double size) {
    static constexpr std::array<Color, 5> colors{
        rgb(0x0f766e),
        rgb(0xb4533c),
        rgb(0x5b6abf),
        rgb(0x8a6a1f),
        rgb(0x8c4a7d),
    };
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
             Fill(RoundedRectangle{size * 0.3}, colors[sum % colors.size()]);
         }};
});

} // namespace mail

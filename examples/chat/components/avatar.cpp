#include "components/avatar.hpp"

#include "model.hpp"
#include "theme.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

#include <cstddef>

namespace chat {

Component const avatar([](std::size_t person,
                          double size,
                          ColorStyle around) {
    Person const &who = people[person];

    Text(who.initials)
       | Font{
           .size = size * 0.36,
           .weight = Weight::Semibold,
       }
       | Foreground{kWhite}
       | Frame{size, size}
       | Background{[=] {
             Fill(Circle{}, who.color);
         }}
       | Overlay{{Align::End, Align::End}, [=] {
                     Fill(
                        Circle{},
                        who.status,
                        Border{around, 2})
                        | Frame{12, 12};
                 }};
});

} // namespace chat

#include "components/empty_page.hpp"

#include "style.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

#include <string>

namespace notes {

Component const empty_page([](char const *file,
                              std::string text) {
    Column({.spacing = 12}, [=] {
        Image(file, Fit::Contain)
           | Frame{36, 36};
        Text(text)
           | Font{.size = 14};
    }) | Foreground{foreground::muted}
       | Frame{kInfinity, kInfinity}
       | Background{background::page};
});

} // namespace notes

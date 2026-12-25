#include "screens/mail_screen.hpp"

#include "components/mail_list.hpp"
#include "components/reader.hpp"
#include "components/sidebar.hpp"
#include "model.hpp"
#include "screens/editor.hpp"
#include "theme.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

namespace mail {

Component const mail_screen([](Mailbox box) {
    ProvideTheme(*box.dark ? kDark : kLight, [=] {
        auto const messages = [=] {
            SplitView(
                box.list_width, {.min = 260, .max = 480, .min_rest = 360, .line = background::line},
                [=] { Keyed(static_cast<int>(*box.folder), mail_list, box); }, // each folder starts at its top
                [=] { reader(box); });
        };
        // The smallest right side is the list, the reader, and their line.
        SplitView(box.sidebar_width, {.min = 180, .max = 280, .min_rest = 260 + 360 + 1, .hidden = *box.sidebar_hidden, .line = background::line}, [=] { Box([=] { sidebar(box); }) | Transition{.offset = {-40, 0}}; }, messages)
           | Animated{*box.sidebar_hidden}
           | Foreground{foreground::primary}
           | Sheet{box.writing, [=] { editor(box); }};
    });
});

} // namespace mail

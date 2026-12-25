#include "screens/mail_screen.hpp"

#include "components/mail_list.hpp"
#include "components/reader.hpp"
#include "components/sidebar.hpp"
#include "model.hpp"
#include "screens/editor.hpp"
#include "theme.hpp"

#include "compose/appkit/widgets.hpp"

#include "compose/composition/component.hpp"

namespace mail {

Component const mail_screen([](Mailbox box) {
    ProvideTheme(*box.dark ? kDark : kLight, [=] {
        Row([=] {
            sidebar(box);
            Keyed(static_cast<int>(*box.folder), mail_list, box); // each folder starts at its top
            Fill(Rectangle{}, background::line)
               | Frame{.width = 1};
            reader(box);
        }) | Foreground{foreground::primary}
           | Sheet{box.writing, [=] { editor(box); }};
    });
});

} // namespace mail

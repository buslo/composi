// All the controls in one window. Run it with `pnpm example:controls`.
#include "screens/settings.hpp"

#include "compose/ui/run.hpp"
#include "compose/ui/widgets.hpp"

#include "compose/reactive/state.hpp"

using namespace compose;
using namespace compose::ui;
using namespace controls;

int main() {
    return run([] {
        State locked{false};

        MenuBar([=] {
            SubMenu("Profile",
                    [=] {
                        MenuItem("Locked",
                                 [=] {
                                     locked = !*locked;
                                 },
                                 {
                                     .shortcut = Shortcut{"l"},
                                     .checked = *locked,
                                 });
                    });
        });

        Window({
                   .title = "Controls",
                   .width = 460,
                   .height = 720,
                   .min_width = 420,
               },
               [=] {
                   Scroll([=] {
                       settings(locked);
                   });
               });
    });
}

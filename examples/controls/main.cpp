// All the controls in one window. Run it with `pnpm example:controls`.
#include "assets.hpp"
#include "screens/long_list.hpp"
#include "screens/settings.hpp"

#include "composi/ui/run.hpp"
#include "composi/ui/widgets.hpp"

#include "composi/reactive/state.hpp"

using namespace composi;
using namespace composi::ui;
using namespace controls;

enum class Page { Controls,
                  List };

int main() {
    return run([] {
        State locked{false};
        State page{Page::Controls};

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
                   TabView(page, {
                                     {Page::Controls, "Controls", assets::icons::sliders_horizontal, [=] { Scroll([=] { settings(locked); }); }},
                                     {Page::List, "List", assets::icons::list, [] { long_list(); }},
                                 });
               });
    });
}

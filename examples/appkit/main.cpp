// A counter, with a second window for the help. Run it with `pnpm example:appkit`.
#include "composi/ui/run.hpp"
#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"

#include <string>

using namespace composi;
using namespace composi::ui;

namespace {

Component const counter([](State<bool> help) {
    State count{0};

    Column({.spacing = 16}, [=] {
        Text(std::to_string(*count))
           | Font{
               .size = 64,
               .weight = Weight::Bold,
           };
        Row({.spacing = 8}, [=] {
            Button("Remove", [=] {
                count = *count - 1;
            });
            Button("Add", [=] {
                count = *count + 1;
            });
            Button(*help ? "Hide help" : "Help", [=] {
                help = !*help;
            });
        });
        if (*count >= 10) {
            Text("That is a large number.")
               | Foreground{{0.9, 0.3, 0.2}};
        }
    }) | Padding{32}
       | Background{[] {
             Fill(RoundedRectangle{16}, {0.5, 0.5, 0.5, 0.12});
         }}
       | Overlay{{Align::End, Align::Start}, [=] {
                     if (*count != 0) {
                         Text("Reset")
                            | Font{.size = 11}
                            | Padding{10}
                            | OnClick{[=] {
                                  count = 0;
                              }};
                     }
                 }};
});

} // namespace

int main() {
    return run([] {
        State help{false};

        Window(
           {
               .title = "Counter",
           },
           [=] {
               counter(help);
           });

        if (*help) {
            Window(
               {
                   .title = "Help",
                   .width = 280,
                   .height = 120,
                   .on_close = [=] {
                       help = false;
                   },
               },
               [] {
                   Text("Press Add or Remove. The number turns into a warning at ten.")
                      | Padding{20};
               });
        }
    });
}

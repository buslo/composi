// A chat window with servers, channels, messages, and members. Run it with `pnpm example:chat`.
// It has no server, so nobody answers.
#include "screens/chat_screen.hpp"

#include "compose/ui/run.hpp"
#include "compose/ui/widgets.hpp"

using namespace compose;
using namespace compose::ui;
using namespace chat;

int main() {
    return run([] {
        Window({
                   .title = "Chat",
                   .width = 1100,
                   .height = 720,
                   .min_width = 1000,
                   .min_height = 500,
                   .title_bar = false,
               },
               [] {
                   chat_screen();
               });
    });
}

// A chat window with servers, channels, messages, and members. Run it with `pnpm example:chat`.
// It has no server, so nobody answers.
#include "screens/chat_screen.hpp"

#include "composi/ui/run.hpp"
#include "composi/ui/widgets.hpp"

using namespace composi;
using namespace composi::ui;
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

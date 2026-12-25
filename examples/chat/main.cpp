// A chat window with servers, channels, messages, and members. Run it with `pnpm example:chat`.
// Its server is in memory, so nobody answers.
#include "screens/chat_screen.hpp"
#include "server.hpp"

#include "composi/query/client.hpp"
#include "composi/ui/run.hpp"
#include "composi/ui/widgets.hpp"

#include <memory>

using namespace composi;
using namespace composi::ui;
using namespace chat;

int main() {
    QueryClient const client{std::make_shared<Backend>()};
    return run([=] {
        Window(
           {
               .title = "Chat",
               .width = 1100,
               .height = 720,
               .min_width = 1000,
               .min_height = 500,
               .title_bar = false,
           },
           [=] {
               ProvideQueries(client, [] {
                   chat_screen();
               });
           });
    });
}

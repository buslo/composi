#include "components/composer.hpp"

#include "assets.hpp"
#include "components/icon.hpp"
#include "theme.hpp"

#include "compose/appkit/widgets.hpp"

#include "compose/composition/component.hpp"
#include "compose/reactive/state.hpp"

#include <string>

namespace chat {

Component const composer([](ChannelPtr channel, State<bool> focused) {
    auto const send = [=] {
        std::string const text = *channel->draft;
        if (!text.empty()) {
            channel->add(0, text);
            channel->draft = "";
        }
    };

    Row({.spacing = 12}, [=] {
        icon(assets::icons::smile, 20)
           | Foreground{foreground::muted}
           | OnClick{[=] {
                 channel->draft = *channel->draft + "🙂";
                 focused = true;
             }}
           | Accessibility{.label = "Add a smile"};
        TextEditor(channel->draft, {.placeholder = "Message #" + channel->name, .on_submit = send, .max_lines = 8})
           | Font{.size = 14}
           | Focused{focused};
        Text("Send")
           | Font{.weight = Weight::Semibold}
           | Foreground{(*channel->draft).empty() ? foreground::muted : ColorStyle(kWhite)}
           | Padding{14, 6}
           | Background{[=] {
                 Fill(Capsule{}, (*channel->draft).empty() ? background::selected : PaintStyle(kAccent));
             }}
           | OnClick{send};
    }) | Padding{12, 10}
       | Background{[] {
             Fill(RoundedRectangle{8}, background::field);
         }}
       | Padding{16, 0, 16, 20} | Background{background::bar};
});

} // namespace chat

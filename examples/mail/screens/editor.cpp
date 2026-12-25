#include "screens/editor.hpp"

#include "theme.hpp"

#include "compose/appkit/widgets.hpp"

#include "compose/composition/component.hpp"
#include "compose/reactive/state.hpp"

#include <optional>
#include <string>

namespace mail {

Component const editor([](Mailbox box) {
    auto const line = [] {
        Fill(Rectangle{}, background::line)
           | Frame{.height = 1};
    };
    auto const field = [=](std::string const &label, State<std::string> text) {
        Row({.spacing = 8}, [=] {
            Text(label)
               | Foreground{foreground::muted}
               | Frame{.width = 56, .align = {Align::Start, Align::Center}};
            TextField(text) | Accessibility{.label = label};
        }) | Padding{0, 10};
        line();
    };

    Column([=] {
        Text("New message")
           | Font{.size = 17, .weight = Weight::Bold}
           | kLeft
           | Padding{0, 0, 0, 6};
        field("To", box.to);
        field("Subject", box.subject);
        TextEditor(box.body, {.placeholder = "Write your message"})
           | Font{.size = 14}
           | Padding{0, 12};
        Row({.spacing = 8}, [=] {
            Button("Discard", [=] { box.finish(std::nullopt); }, ButtonStyle::Destructive);
            Spacer();
            Button("Save draft", [=] { box.finish(Folder::Drafts); })
               | Shortcut{.key = kEscapeKey, .command = false};
            Button("Send", [=] { box.finish(Folder::Sent); }, ButtonStyle::Primary)
               | Shortcut{.key = kReturnKey}
               | Disabled{(*box.to).empty()};
        });
    }) | Padding{20}
       | Frame{560, 440}
       | Background{[] { Fill(RoundedRectangle{14}, background::paper); }}
       | Foreground{foreground::primary};
});

} // namespace mail

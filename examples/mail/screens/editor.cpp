#include "screens/editor.hpp"

#include "assets.hpp"
#include "theme.hpp"

#include "composi/query/mutation.hpp"
#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace mail {

Component const editor([](Mailbox box) {
    State over{false}; // a file is above the editor
    Mutation<SaveMail> const save;
    Mutation<DeleteMail> const remove;

    /// Closes the editor after the server has the text. After an error, the editor stays open, so the user loses nothing.
    auto const save_in = [=](Folder folder) {
        std::optional<int> const draft = *box.draft;
        save(
           {Mail{
                .from = "Me",
                .to = *box.to,
                .subject = *box.subject,
                .time = "Now",
                .body = *box.body,
                .folder = folder,
                .attachment = *box.attachment,
            },
            draft},
           {.on_success = [=] {
               box.writing = false;
               if (draft) {
                   box.close(*draft);
               }
           }});
    };
    /// The request continues after the editor closes.
    auto const discard = [=] {
        if (std::optional<int> const draft = *box.draft) {
            remove(
               *draft,
               {.on_success = [=] {
                   box.close(*draft);
               }});
        }
        box.writing = false;
    };
    bool const is_empty = (*box.to).empty() && (*box.subject).empty() && (*box.body).empty() && (*box.attachment).empty();
    bool const is_saving = save.is_loading();
    auto const failure = save.failure();
    auto const attach = [=](std::vector<std::filesystem::path> const &files) {
        box.attachment = files[0].filename().string();
    };
    auto const line = [] {
        Fill(Rectangle{}, background::line)
           | Frame{.height = 1};
    };
    auto const field = [=](std::string const &label, State<std::string> text) {
        Row({.spacing = 8}, [=] {
            Text(label)
               | Foreground{foreground::muted}
               | Frame{
                   .width = 56,
                   .align = {Align::Start, Align::Center},
               };
            TextField(text) | Accessibility{.label = label};
        }) | Padding{0, 10};
        line();
    };

    Column([=] {
        Text("New message")
           | Font{
               .size = 17,
               .weight = Weight::Bold,
           }
           | kLeft
           | Padding{0, 0, 0, 6};
        field("To", box.to);
        field("Subject", box.subject);
        TextEditor(box.body, {.placeholder = "Write your message"})
           | Font{.size = 14}
           | Padding{0, 12};
        if (failure) {
            Text(failure->message() + ". Your text is still here.")
               | Foreground{kProblem}
               | kLeft
               | Padding{0, 0, 0, 10};
        }
        Row({.spacing = 8}, [=] {
            Button(
               "Discard",
               discard,
               ButtonStyle::Destructive)
               | Disabled{is_saving};
            Button(
               [=] {
                   Label(
                      (*box.attachment).empty() ? "Attach…" : *box.attachment,
                      assets::icons::paperclip);
               },
               [=] {
                   open_file_dialog({.button = "Attach"}, attach);
               })
               | MaxLines{1};
            Spacer();
            if (is_saving) {
                Spinner();
            }
            Button(
               "Save draft",
               [=] {
                   is_empty ? discard() : save_in(Folder::Drafts);
               })
               | Shortcut{
                   .key = kEscapeKey,
                   .command = false,
               }
               | Disabled{is_saving};
            Button(
               "Send",
               [=] {
                   save_in(Folder::Sent);
               },
               ButtonStyle::Primary)
               | Shortcut{.key = kReturnKey}
               | Disabled{is_saving || (*box.to).empty()};
        });
    }) | Padding{20}
       | Frame{560, 440}
       | Background{[=] {
             Fill(
                RoundedRectangle{14},
                background::paper,
                Border{*over ? foreground::accent : background::paper, 2});
         }}
       | DropTarget<Files>{[=](Files const &files) {
                               attach(files.paths);
                           },
                           over}
       | Foreground{foreground::primary};
});

} // namespace mail

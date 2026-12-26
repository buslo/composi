#include "screens/tray_screen.hpp"

#include "assets.hpp"
#include "components/avatar.hpp"
#include "components/icon_button.hpp"
#include "components/problem_page.hpp"
#include "theme.hpp"

#include "composi/query/paged_query.hpp"
#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <string>
#include <vector>

namespace mail {

namespace {

constexpr std::size_t kMostMails = 5;

Component const tray_row([](Mailbox box,
                            Mail mail) {
    State hovered{false};

    Row({.spacing = 10}, [=] {
        avatar(mail.from, 30);
        Column(
           {
               .spacing = 2,
               .align = Align::Start,
           },
           [=] {
               Row({.spacing = 6}, [=] {
                   Text(mail.from)
                      | Font{.weight = Weight::Semibold}
                      | MaxLines{1}
                      | kLeft;
                   Text(mail.time)
                      | Font{.size = 11}
                      | Foreground{foreground::muted};
               });
               Text(mail.subject.empty() ? "No subject" : mail.subject)
                  | Font{.size = 12}
                  | MaxLines{1}
                  | Foreground{foreground::muted};
           });
    }) | Padding{8, 7}
       | kLeft
       | Background{[=] {
             if (*hovered) {
                 Fill(RoundedRectangle{8}, background::hovered);
             }
         }}
       | Hovered{hovered}
       | OnClick{[=] {
             box.open_window();
             box.show_in(Folder::Inbox, mail);
         }};
});

void mails_page(Mailbox const &box,
                std::vector<Mail> const &mails) {
    std::vector<Mail> unread;
    std::ranges::copy_if(
       mails,
       std::back_inserter(unread),
       &Mail::unread);
    if (unread.empty()) {
        Text("No unread messages")
           | Foreground{foreground::muted}
           | Frame{kInfinity, kInfinity};
        return;
    }
    Column({.spacing = 2}, [=] {
        for (std::size_t i = 0; i < std::min(unread.size(), kMostMails); ++i) {
            Keyed(
               unread[i].id,
               tray_row,
               box,
               unread[i]);
        }
    }) | Padding{8, 0}
       | Frame{
           .width = kInfinity,
           .height = kInfinity,
           .align = {Align::Center, Align::Start},
       };
}

} // namespace

Component const tray_screen([](Mailbox box) {
    PagedQuery<ListMails> const mails(ListMails::Input{.folder = Folder::Inbox});

    ProvideTheme(box.is_dark() ? kDark : kLight, [=] {
        Column({.spacing = 0}, [=] {
            Row([=] {
                Text("Unread")
                   | Font{
                       .size = 15,
                       .weight = Weight::Bold,
                   };
                Spacer();
                icon_button(
                   assets::icons::square_pen,
                   "New message",
                   false,
                   [=] {
                       box.open_window();
                       box.write();
                   });
            }) | Padding{16, 10, 10, 6};
            if (auto const all = mails.value()) {
                if (auto const failure = mails.failure()) {
                    problem_bar(failure->message(), mails.reload);
                }
                mails_page(box, *all);
            } else {
                mails.match({
                    {when::loading, [] {
                         Spinner() | Frame{kInfinity, kInfinity};
                     }},
                    {when::failure, [=](Failure const &failure) {
                         problem_page(failure.message(), mails.reload);
                     }},
                });
            }
            Divider();
            Button("Open Heron", [=] {
                box.open_window();
            }) | Padding{10};
        }) | Foreground{foreground::primary}
           | Background{background::paper}
           | Frame{320, 380};
    });
});

} // namespace mail

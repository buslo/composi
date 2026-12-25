#include "components/message_row.hpp"

#include "components/avatar.hpp"
#include "server.hpp"
#include "theme.hpp"

#include "composi/query/mutation.hpp"
#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>

namespace chat {

namespace {

Component const reaction_button([](ChannelPtr channel,
                                   int message,
                                   Reaction reaction) {
    Mutation<React> const react;

    Row({.spacing = 5}, [=] {
        Text(reaction.emoji);
        Text(std::to_string(reaction.count))
           | Font{
               .size = 12,
               .weight = Weight::Semibold,
           }
           | Foreground{reaction.mine ? foreground::strong : foreground::muted};
    }) | Padding{8, 3}
       | Background{[=] {
             Fill(
                RoundedRectangle{8},
                reaction.mine ? PaintStyle(rgb(0x5865f2, 0.3)) : background::chip,
                Border{reaction.mine ? ColorStyle(kAccent) : background::chip});
         }}
       | OnClick{[=] {
             react({
                 channel->id,
                 message,
                 reaction.emoji,
                 !reaction.mine,
             });
         }};
});

Component const quick_reaction([](ChannelPtr channel,
                                  int message,
                                  std::string emoji,
                                  bool mine) {
    State hovered{false};
    Mutation<React> const react;

    Text(emoji)
       | Padding{6, 3}
       | Background{[=] {
             if (*hovered) {
                 Fill(RoundedRectangle{6}, background::selected);
             }
         }}
       | OnClick{[=] {
             react({
                 channel->id,
                 message,
                 emoji,
                 !mine,
             });
         }}
       | Hovered{hovered};
});

} // namespace

Component const message_row([](ChannelPtr channel,
                               Message message,
                               bool first) {
    State hovered{false};

    Row(
       {
           .spacing = 14,
           .align = Align::Start,
       },
       [=] {
           if (first) {
               avatar(
                  message.author,
                  40,
                  background::chat);
           } else {
               Spacer()
                  | Frame{40, 1};
           }
           Column(
              {
                  .spacing = 4,
                  .align = Align::Start,
              },
              [=] {
                  if (first) {
                      Row(
                         {
                             .spacing = 8,
                             .align = Align::End,
                         },
                         [=] {
                             Text(people[message.author].name)
                                | Font{
                                    .size = 14,
                                    .weight = Weight::Semibold,
                                }
                                | Foreground{people[message.author].color};
                             Text(message.time)
                                | Font{.size = 11}
                                | Foreground{foreground::muted};
                         });
                  }
                  if (!message.text.empty()) {
                      Text(message.text)
                         | Font{.size = 14};
                  }
                  if (!message.image.empty()) {
                      Image(message.image, Fit::Cover)
                         | Frame{320, 180}
                         | Clip{RoundedRectangle{8}};
                  }
                  if (!message.reactions.empty()) {
                      Row({.spacing = 4}, [=] {
                          for (Reaction const &reaction : message.reactions) {
                              Keyed(
                                 reaction.emoji,
                                 reaction_button,
                                 channel,
                                 message.id,
                                 reaction);
                          }
                      });
                  }
              });
       })
       | kLeft
       | Padding{16, 2}
       | Background{[=] {
             if (*hovered) {
                 Fill(Rectangle{}, background::hovered);
             }
         }}
       | Overlay{{Align::End, Align::Start}, [=] {
                     if (*hovered) {
                         Row([=] {
                             for (std::string const emoji : {"👍", "🎉", "👀"}) {
                                 bool const mine = std::ranges::contains(
                                    message.reactions,
                                    std::pair(emoji, true),
                                    [](Reaction const &one) {
                                        return std::pair(one.emoji, one.mine);
                                    });
                                 Keyed(
                                    emoji,
                                    quick_reaction,
                                    channel,
                                    message.id,
                                    emoji,
                                    mine);
                             }
                         })
                            | Background{[] {
                                  Fill(
                                     RoundedRectangle{6},
                                     background::chip,
                                     Border{background::line});
                              }}
                            | Padding{0, 0, 16, 0};
                     }
                 }}
       | Hovered{hovered}
       | Padding{
           0,
           first ? 10.0 : 0.0,
           0,
           0,
       };
});

} // namespace chat

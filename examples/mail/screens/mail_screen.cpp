#include "screens/mail_screen.hpp"

#include "assets.hpp"
#include "components/icon.hpp"
#include "components/icon_button.hpp"
#include "components/mail_list.hpp"
#include "components/reader.hpp"
#include "components/sidebar.hpp"
#include "mailbox.hpp"
#include "screens/editor.hpp"
#include "theme.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"

#include <algorithm>
#include <optional>

namespace mail {

namespace {

/// Each column starts with a bar in place of the title bar of the system. The bar at the left edge of the window has the window buttons.
NavigationStyle mail_style(Mailbox box) {
    return NavigationStyle{[=](NavigationStyleConfiguration const &configuration) {
        State hovered{false};
        WindowMetrics const &metrics = window_metrics.current();
        bool const is_stack = metrics.width_tier == SizeTier::Compact;
        bool const is_list = configuration.has_title;
        bool const is_sidebar = !is_list && !configuration.has_actions;
        bool const hidden = *box.sidebar_hidden;
        bool const is_first = is_stack || is_sidebar || (hidden && (is_list || metrics.width_tier == SizeTier::Medium));

        Column([=] {
            WindowDragBox(
               {.window_buttons = is_first ? std::optional(Alignment{Align::Start, Align::Center}) : std::nullopt},
               [=] {
                   Row({.spacing = 8}, [=] {
                       if (configuration.can_go_back) {
                           configuration.back_button([=] {
                               Row({.spacing = 4}, [=] {
                                   icon(assets::icons::chevron_left, 16);
                                   (configuration.has_previous_title ? configuration.previous_title() : Text("Folders"))
                                      | Font{.weight = Weight::Medium}
                                      | MaxLines{1};
                               }) | Foreground{foreground::accent}
                                  | Padding{6, 6, 10, 6}
                                  | Background{[=] {
                                        if (*hovered) {
                                            Fill(RoundedRectangle{8}, background::hovered);
                                        }
                                    }}
                                  | Hovered{hovered};
                           });
                       } else if (is_list) {
                           icon_button(
                              assets::icons::panel_left,
                              hidden ? "Show the sidebar" : "Hide the sidebar",
                              false,
                              [=] {
                                  box.sidebar_hidden = !hidden;
                              });
                       }
                       configuration.title()
                          | Font{
                              .size = 17,
                              .weight = Weight::Bold,
                          }
                          | MaxLines{1};
                       Spacer();
                       configuration.actions();
                   }) | Padding{
                       is_first ? std::max(12.0, metrics.buttons.width_at(Align::Start)) : 12,
                       0,
                       12,
                       0,
                   };
               })
               | Frame{.height = 52};
            if (configuration.has_search) {
                configuration.search() | Padding{12, 0, 12, 10};
            }
            configuration.screen();
        }) | Background{is_sidebar ? background::sidebar : is_list ? background::list
                                                                   : background::paper};
    }};
}

} // namespace

Component const mail_screen([](Mailbox box) {
    NavigationSplitViewOptions const options{
        .min = 180,
        .max = 280,
        .min_rest = 360,
        .hidden = *box.sidebar_hidden,
        .list = NavigationListOptions{
            .width = box.list_width,
            .min = 260,
            .max = 480,
        },
        .placeholder = [] {
            no_mail();
        },
        .detail_placeholder = [] {
            no_mail();
        },
        .line = background::line,
    };
    ProvideTheme(box.is_dark() ? kDark : kLight, [=] {
        NavigationSplitView(
           box.path,
           box.sidebar_width,
           options,
           {
               [=](FolderList) {
                   sidebar(box);
               },
               [=](MailList const &route) {
                   mail_list(box, route.folder);
               },
               [=](OpenMail const &route) {
                   reader(box, route.id);
               },
           })
           | mail_style(box)
           | mail_toolbar
           | mail_search
           | Foreground{foreground::primary}
           | Undoable{box.history}
           | Sheet{box.writing, [=] {
                       editor(box);
                   }}
           | Alert{
               .open = box.failed,
               .title = "The change did not work",
               .message = *box.problem,
           };
    });
});

} // namespace mail

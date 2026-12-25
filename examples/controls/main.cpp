// All the controls in one window. Run it with `pnpm example:controls`.
#include "assets.hpp"
#include "screens/file_table.hpp"
#include "screens/long_list.hpp"
#include "screens/settings.hpp"

#include "composi/query/client.hpp"
#include "composi/ui/run.hpp"
#include "composi/ui/widgets.hpp"

#include "composi/reactive/state.hpp"

#include <memory>

using namespace composi;
using namespace composi::ui;
using namespace controls;

enum class Page {
    Controls,
    List,
    Table
};

enum class Tabs {
    Top,
    Segments,
    Sidebar
};

static TabViewStyle const &tab_style(Tabs tabs) {
    return tabs == Tabs::Top ? TabViewStyle::Top : tabs == Tabs::Segments ? TabViewStyle::Segments
                                                                          : TabViewStyle::Sidebar;
}

int main() {
    QueryClient const client{std::make_shared<NoServer>()};
    return run([=] {
        State locked{false};
        State page{Page::Controls};
        State tabs{Tabs::Top};
        State large_titles{false};

        MenuBar([=] {
            SubMenu("Profile",
                    [=] {
                        MenuItem(
                           "Locked",
                           [=] {
                               locked = !*locked;
                           },
                           {
                               .shortcut = Shortcut{"l"},
                               .checked = *locked,
                           });
                    });
            SubMenu("View", [=] {
                MenuItem(
                   "Tabs at the Top",
                   [=] {
                       tabs = Tabs::Top;
                   },
                   {.checked = *tabs == Tabs::Top});
                MenuItem(
                   "Tabs as Segments",
                   [=] {
                       tabs = Tabs::Segments;
                   },
                   {.checked = *tabs == Tabs::Segments});
                MenuItem(
                   "Tabs in a Sidebar",
                   [=] {
                       tabs = Tabs::Sidebar;
                   },
                   {.checked = *tabs == Tabs::Sidebar});
                MenuItem(
                   "Large Titles",
                   [=] {
                       large_titles = !*large_titles;
                   },
                   {.checked = *large_titles});
            });
        });

        Window(
           {
               .title = "Controls",
               .width = 460,
               .height = 720,
               .min_width = 420,
           },
           [=] {
               TabView(
                  page,
                  {
                      {
                          Page::Controls,
                          "Controls",
                          assets::icons::sliders_horizontal,
                          [=] {
                              ProvideQueries(client, [=] {
                                  Scroll([=] {
                                      settings(locked);
                                  });
                              });
                          },
                      },
                      {
                          Page::List,
                          "List",
                          assets::icons::list,
                          [] {
                              long_list();
                          },
                      },
                      {
                          Page::Table,
                          "Table",
                          assets::icons::table,
                          [] {
                              file_table();
                          },
                      },
                  })
                  | tab_style(*tabs)
                  | (*large_titles ? NavigationStyle::LargeTitle : NavigationStyle::Bar);
           });
    });
}

#include "screens/long_list.hpp"

#include "composi/reactive/state.hpp"

#include <cstddef>
#include <string>
#include <variant>
#include <vector>

namespace controls {

namespace {

struct Rows {
    bool operator==(Rows const &) const = default;
};
struct Details {
    int row = 0;
    bool operator==(Details const &) const = default;
};
struct About {
    bool operator==(About const &) const = default;
};
using Route = std::variant<Rows, Details, About>;

constexpr int kCount = 1000;

std::string row_name(int row) { return "Row " + std::to_string(row); }

Component const all_rows([](NavigationPath<Route> path) {
    State filter{""};

    std::vector<int> rows;
    for (int row = 1; row <= kCount; ++row) {
        if (row_name(row).contains(*filter)) {
            rows.push_back(row);
        }
    }

    // The first screen after this one. Next to it, its row is the selected one.
    auto const open = path.routes();
    auto const *selected = open.size() > 1 ? std::get_if<Details>(&open[1]) : nullptr;
    int const selected_row = selected != nullptr ? selected->row : 0;

    Column([=] {
        TextField(filter, {.placeholder = "Filter"}) | Padding{12, 10};
        Scroll([=] {
            LazyColumn(rows.size(), [=](std::size_t i) { return static_cast<std::size_t>(rows[i]); }, [=](std::size_t i) {
                Text(row_name(rows[i]))
                   | Padding{12, 6}
                   | Frame{.width = kInfinity, .align = {Align::Start, Align::Center}}
                   | Background{[=] { Fill(Rectangle{}, Color{0.5, 0.5, 0.5, rows[i] == selected_row ? 0.25 : 0}); }}
                   | OnClick{[=] { path.select(Details{rows[i]}); }};
            });
        });
    }) | NavigationTitle{"Rows"}
       | NavigationActions{[=] { Button("About", [=] { path.select(About{}); }); }};
});

Component const details([](NavigationPath<Route> path, int row) {
    State note{""};

    Form([=] {
        Section(row_name(row), [=] {
            LabeledContent("Note", [=] {
                TextField(note, {.placeholder = "Stays until you go back"});
            });
        });
    }) | Frame{.width = kInfinity, .height = kInfinity, .align = {Align::Center, Align::Start}}
       | NavigationTitle{row_name(row)}
       | NavigationActions{[=] {
             if (row < kCount) {
                 Button("Next row", [=] { path.push(Details{row + 1}); });
             }
         }};
});

/// In a small window, this screen comes from the bottom, and the others from the side.
Component const about([] {
    Text("A list with 1000 rows") | Frame{kInfinity, kInfinity} | NavigationTitle{"About"} | NavigationTransition::SlideUp;
});

} // namespace

Component const long_list([] {
    NavigationPath<Route> path{Rows{}};
    State width{200.0};
    // The tabs can be at the left of this view, so it needs a wide window.
    NavigationSplitView(path, width, {.split_from = SizeTier::Expanded, .min_rest = 340, .placeholder = [] { Text("Select a row") | Foreground{Color{0.5, 0.5, 0.5}}; }}, {
                                                                                                                                           [=](Rows) { all_rows(path); },
                                                                                                                                           [=](Details const &route) { details(path, route.row); },
                                                                                                                                           [](About) { about(); },
                                                                                                                                       });
});

} // namespace controls

#include "screens/long_list.hpp"

#include "composi/reactive/state.hpp"

#include <cstddef>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace controls {

Component const long_list([] {
    State filter{""};

    std::vector<std::string> rows;
    for (int i = 1; i <= 1000; ++i) {
        if (std::string row = "Row " + std::to_string(i); row.contains(*filter)) {
            rows.push_back(std::move(row));
        }
    }

    Column([=] {
        TextField(filter, {.placeholder = "Filter"}) | Padding{12, 10};
        Scroll([=] {
            LazyColumn(rows.size(), [=](std::size_t i) { return std::hash<std::string>{}(rows[i]); }, [=](std::size_t i) {
                Text(rows[i]) | Padding{12, 6} | Frame{.width = kInfinity, .align = {Align::Start, Align::Center}};
            });
        });
    });
});

} // namespace controls

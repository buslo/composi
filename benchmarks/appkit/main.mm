// Measures an update of a window with many rows. Run it with `pnpm benchmark`.
// The window is not on the screen, so the times have no work of the window server.
#include "../../packages/appkit/src/app.hpp"
#include "../../packages/appkit/src/window.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"
#include "composi/ui/run.hpp"
#include "composi/ui/widgets.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace ui = composi::ui;

namespace {

double milliseconds(std::function<void()> const &work) {
    auto const start = std::chrono::steady_clock::now();
    work();
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

struct Result {
    double median;
    double slowest;
};

/// Runs `work` for at least 15 times and half a second.
Result measure(std::function<void(int)> const &work) {
    std::vector<double> times;
    double total = 0;
    for (int i = 0; i < 15 || total < 500; ++i) {
        @autoreleasepool {
            times.push_back(milliseconds([&] {
                work(i);
            }));
        }
        total += times.back();
    }
    std::ranges::sort(times);
    return {times[times.size() / 2], times.back()};
}

/// The same content as a message in a list: 5 texts and shapes in 3 stacks.
composi::Component const row([](std::size_t index, composi::State<int> first) {
    ui::Row({.spacing = 8}, [=] {
        ui::Fill(ui::RoundedRectangle{8}, ui::Color{0.2, 0.5, 0.5}) | ui::Frame{32, 32};
        ui::Column({.spacing = 2, .align = ui::Align::Start}, [=] {
            ui::Row([=] {
                ui::Text(index == 0 ? "Changed " + std::to_string(*first) : "Sender " + std::to_string(index)) | ui::Font{.weight = ui::Weight::Semibold};
                ui::Spacer();
                ui::Text("09:42");
            });
            ui::Text("A text that is long enough for two lines in a narrow window, as in most lists of messages.") | ui::MaxLines{2};
        });
    }) | ui::Padding{12, 6};
});

void run_case(char const *name, std::size_t count, bool lazy) {
    composi::State<int> const first{0};
    composi::State<double> const width{250.0};
    composi::State<int> const other{0};
    double created = 0;
    Result state{};
    Result split{};
    Result resize{};
    @autoreleasepool {
        std::function<void()> const rows = [=] {
            ui::Scroll([=] {
                if (lazy) {
                    ui::LazyColumn(count, [](std::size_t i) {
                        return i;
                    },
                                   [=](std::size_t i) {
                                       row(i, first);
                                   });
                } else {
                    for (std::size_t i = 0; i < count; ++i) {
                        composi::Keyed(i, row, i, first);
                    }
                }
            });
        };
        std::optional<ui::App> app;
        created = milliseconds([&] {
            app.emplace([=] {
                ui::Window({.width = 900, .height = 700}, [=] {
                    ui::SplitView(width, [=] {
                        ui::Text(std::to_string(*other));
                    },
                                  rows);
                });
            });
            app->update();
        });
        NSWindow *window = app->windows().at(0)->window();
        state = measure([&](int i) {
            first = i + 1;
            app->update();
        });
        split = measure([&](int i) {
            width = 200 + i % 100;
            app->update();
        });
        // The view of the window runs the update by itself.
        resize = measure([&](int i) {
            [window setContentSize:NSMakeSize(800 + i % 100, 700)];
        });
    }
    std::printf("%-12s %7zu %9.1f %9.2f (%6.1f) %9.2f (%6.1f) %9.2f (%6.1f)\n", name, count, created, state.median, state.slowest, split.median, split.slowest, resize.median, resize.slowest);
}

} // namespace

int main() {
    [NSApplication sharedApplication];
    std::puts("Milliseconds: the median, and the slowest one in parentheses. One frame at 120 Hz has 8.3.\n");
    std::printf("%-12s %7s %9s %18s %18s %18s\n", "rows", "count", "create", "change one text", "drag a split", "resize the window");
    for (std::size_t const count : {100, 1000, 3000}) {
        run_case("Column", count, false);
    }
    for (std::size_t const count : {1000, 100000}) {
        run_case("LazyColumn", count, true);
    }
}

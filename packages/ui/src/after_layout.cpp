#include "composi/ui/platform/platform.hpp"

#include <functional>
#include <utility>
#include <vector>

namespace composi::ui {
namespace {

/// On the one UI thread.
std::vector<std::function<void()>> &tasks() {
    static std::vector<std::function<void()>> all;
    return all;
}

} // namespace

void after_layout(std::function<void()> write) {
    tasks().push_back(std::move(write));
}

bool run_after_layout() {
    auto const all = std::exchange(tasks(), {});
    for (auto const &write : all) {
        write();
    }
    return !all.empty();
}

} // namespace composi::ui

#pragma once

#include <utility>
#include <vector>

namespace composi {

/// The result of `topo_sort`.
struct TopoResult {
    std::vector<int> order;               // node indices, producers before consumers
    std::vector<std::vector<int>> groups; // the connected components
    bool has_cycle = false;               // if true, `order` is partial
};

/// Orders the nodes [0, n). An edge {from, to} means that `from` runs before `to`.
TopoResult topo_sort(int n,
                     std::vector<std::pair<int, int>> const &edges);

} // namespace composi

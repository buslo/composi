#include "composi/reactive/topo_sort.hpp"

#include <cstddef>
#include <numeric>
#include <utility>
#include <vector>

namespace composi {
namespace {

/// Union-find over [0, n).
class DisjointSet {
public:
    explicit DisjointSet(int n)
        : parent_(static_cast<std::size_t>(n)) {
        std::iota(
           parent_.begin(),
           parent_.end(),
           0);
    }

    int find(int node) {
        while (parent_[node] != node) {
            parent_[node] = parent_[parent_[node]];
            node = parent_[node];
        }
        return node;
    }

    void unite(int a,
               int b) {
        parent_[find(a)] = find(b);
    }

private:
    std::vector<int> parent_;
};

std::vector<std::vector<int>> connected_components(int n,
                                                   std::vector<std::pair<int, int>> const &edges) {
    DisjointSet set(n);
    for (auto const &[from, to] : edges) {
        set.unite(from, to);
    }
    std::vector<std::vector<int>> by_root(static_cast<std::size_t>(n));
    for (int node = 0; node < n; ++node) {
        by_root[set.find(node)].push_back(node);
    }
    std::erase_if(by_root, [](auto const &group) {
        return group.empty();
    });
    return by_root;
}

/// Kahn's algorithm. The result omits each node that is on a cycle or after one.
std::vector<int> producers_first(int n,
                                 std::vector<std::pair<int, int>> const &edges) {
    std::vector<std::vector<int>> consumers(static_cast<std::size_t>(n));
    std::vector<int> waiting_for(static_cast<std::size_t>(n), 0);
    for (auto const &[from, to] : edges) {
        consumers[from].push_back(to);
        ++waiting_for[to];
    }

    std::vector<int> order;
    order.reserve(static_cast<std::size_t>(n));
    for (int node = 0; node < n; ++node) {
        if (waiting_for[node] == 0) {
            order.push_back(node);
        }
    }
    for (std::size_t next = 0; next < order.size(); ++next) {
        for (int const consumer : consumers[order[next]]) {
            if (--waiting_for[consumer] == 0) {
                order.push_back(consumer);
            }
        }
    }
    return order;
}

} // namespace

TopoResult topo_sort(int n,
                     std::vector<std::pair<int, int>> const &edges) {
    TopoResult result;
    result.order = producers_first(n, edges);
    result.groups = connected_components(n, edges);
    result.has_cycle = result.order.size() != static_cast<std::size_t>(n);
    return result;
}

} // namespace composi

#pragma once

#include "composi/composition/applier.hpp"
#include "composi/composition/node.hpp"

#include <algorithm>
#include <cstdint>
#include <map>
#include <span>
#include <vector>

namespace composi::test_support {

/// An Applier that records each call and returns a different fake handle for each create.
struct RecordingApplier : Applier {
    struct Op {
        char kind; // 'c' create, 'u' update, 'd' destroy
        PlatformHandle handle;
        PlatformHandle parent; // null unless the kind is 'c'
    };
    std::vector<Op> ops;
    std::map<PlatformHandle, std::vector<PlatformHandle>> order; // the last arrange() for each parent
    std::uintptr_t last_handle = 0;

    PlatformHandle create(Node const &node,
                          PlatformHandle parent) override {
        auto *handle = reinterpret_cast<PlatformHandle>(++last_handle);
        ops.push_back({
            'c',
            handle,
            parent,
        });
        node.apply(handle);
        return handle;
    }
    void update(PlatformHandle handle,
                Node const &node) override {
        ops.push_back({
            'u',
            handle,
            nullptr,
        });
        node.apply(handle);
    }
    void destroy(PlatformHandle handle) override {
        ops.push_back({
            'd',
            handle,
            nullptr,
        });
    }
    void arrange(PlatformHandle parent,
                 std::span<PlatformHandle const> children) override {
        order[parent].assign(children.begin(), children.end());
    }

    int count(char kind) const {
        return static_cast<int>(std::ranges::count(
           ops,
           kind,
           &Op::kind));
    }
    void clear() {
        ops.clear();
    }
};

} // namespace composi::test_support

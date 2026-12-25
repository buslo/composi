#pragma once

#include "composi/composition/local.hpp"
#include "composi/composition/node.hpp"
#include "composi/reactive/deps.hpp"
#include "composi/reactive/scope.hpp"

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace composi {

/// The live counterpart of a Node. It stays when a component runs again, if the new node matches it.
struct Instance {
    std::size_t type; // the hash of each type in the modifier chain
    std::optional<std::size_t> key;
    PlatformHandle handle = nullptr;       // null for a grouping node
    PlatformHandle child_handle = nullptr; // `handle`, or the nearest one above it
    detail::Locals locals;
    std::vector<std::unique_ptr<Instance>> children;

    Instance *host = nullptr;             // the nearest instance above with a platform object, or the root
    std::vector<PlatformHandle> arranged; // set only for a host: the last list that Applier::arrange() got
    bool reconciling = false;             // set only for a host: a reconcile below it is in progress

    // Set only for a component.
    std::function<void()> component_body;
    std::unique_ptr<Scope> scope;

    struct Sink {
        std::size_t link; // the position in the modifier chain
        Deps deps;
        std::unique_ptr<Scope> scope;
    };
    std::vector<Sink> sinks;

    explicit Instance(std::size_t t)
        : type(t) {}
};

} // namespace composi

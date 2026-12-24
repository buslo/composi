#pragma once

#include "compose/composition/node.hpp"

#include <span>

namespace compose {

/// The interface that a platform implements. The reconciler calls it for each node that is not a grouping node.
struct Applier {
    virtual ~Applier() = default;

    /// Creates the platform object, applies the node to it, and attaches it to `parent` (null at the root).
    virtual PlatformHandle create(Node const &node, PlatformHandle parent) = 0;

    /// Applies the new description to an object that stays.
    virtual void update(PlatformHandle handle, Node const &node) = 0;

    /// Destroys the object. Its children are already gone.
    virtual void destroy(PlatformHandle handle) = 0;

    /// Gives all children of `parent` in their declaration order. The reconciler calls it when that list changes.
    /// Override it on a platform where the order of siblings matters.
    virtual void arrange(PlatformHandle /*parent*/, std::span<PlatformHandle const> /*children*/) {}
};

} // namespace compose

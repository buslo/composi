#pragma once

#include "composi/composition/local.hpp"
#include "composi/reactive/deps.hpp"

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace composi {

/// A pointer to a platform object, such as an NSWindow. Only the platform code casts it back.
using PlatformHandle = void *;

struct Node;
using NodePtr = std::shared_ptr<Node>;
using NodeList = std::vector<NodePtr>;

/// A description of one object in the tree. The reconciler compares it with the live Instance.
struct Node {
    virtual ~Node() = default;

    /// Writes the values of this node to the platform object.
    virtual void apply(PlatformHandle target) const = 0;

    /// True if this node has no platform object of its own.
    virtual bool is_grouping() const {
        return false;
    }

    /// The body that emits the children of a component. Null for other nodes.
    virtual std::function<void()> const *recompose_body() const {
        return nullptr;
    }

    /// The children of a container node. Their platform objects attach to the object of this node.
    virtual NodeList build_content() const {
        return {};
    }

    /// The Local values that this node sets for its children.
    virtual std::span<LocalValue const> provided_locals() const {
        return {};
    }

    /// A body that runs at creation, and again when a cell that it read changes. Empty if there is none.
    virtual std::function<void()> make_sink(PlatformHandle) const {
        return {};
    }

    /// The values that the sink captures. An update makes the sink again only if they changed.
    virtual Deps sink_deps() const {
        return {};
    }

    /// A number that separates two nodes of the same type that must not replace each other in place.
    /// A container returns NodeBuilder::identity(). A node with an optional sink returns whether it has the sink.
    virtual std::size_t identity_salt() const {
        return 0;
    }

    /// The node that this modifier wraps. Null for the innermost node.
    NodePtr inner;

    /// The identity of this node among its siblings of the same type. Without a key, their order is the identity.
    std::optional<std::size_t> key;
};

/// The base of a node that wraps another node.
struct NodeModifier : Node {
    void apply(PlatformHandle target) const override {
        if (inner) {
            inner->apply(target);
        }
    }

    NodeList build_content() const override {
        if (!inner) {
            return {};
        }
        return inner->build_content();
    }

    // A modifier around a grouping node, such as wrap_locals(), is a grouping node too.
    bool is_grouping() const override {
        return inner && inner->is_grouping();
    }
    std::function<void()> const *recompose_body() const override {
        return inner ? inner->recompose_body() : nullptr;
    }
    std::span<LocalValue const> provided_locals() const override {
        return inner ? inner->provided_locals() : std::span<LocalValue const>{};
    }
};

} // namespace composi

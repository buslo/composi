#pragma once

#include "composi/composition/node.hpp"

#include <functional>

namespace composi {

/// Collects the nodes that a builder function declares.
class BuildContext {
public:
    /// The context of the builder that runs on this thread, or null.
    static BuildContext *current();

    /// Adds a node to the current context. Without a context, the node is dropped.
    static void emit(NodePtr node);

    void add(NodePtr node);

    /// Moves the nodes out, in declaration order.
    NodeList take();

private:
    NodeList nodes_;
};

/// Sets BuildContext::current() for the lifetime of this object.
class BuildScope {
public:
    explicit BuildScope(BuildContext &context);
    ~BuildScope();
    BuildScope(BuildScope const &) = delete;
    BuildScope &operator=(BuildScope const &) = delete;

private:
    BuildContext *previous_;
};

/// Runs `body` in a new context, and returns the nodes that it declared.
NodeList collect_nodes(std::function<void()> const &body);

/// The platform object that the children of the running component attach to. Null at the root.
PlatformHandle current_build_handle();

/// Sets current_build_handle() for the lifetime of this object.
class BuildHandleScope {
public:
    explicit BuildHandleScope(PlatformHandle handle);
    ~BuildHandleScope();
    BuildHandleScope(BuildHandleScope const &) = delete;
    BuildHandleScope &operator=(BuildHandleScope const &) = delete;

private:
    PlatformHandle previous_;
};

} // namespace composi

#pragma once

#include "composi/composition/applier.hpp"
#include "composi/composition/instance.hpp"
#include "composi/composition/node_builder.hpp"
#include "composi/composition/reconcile.hpp"
#include "composi/reactive/scope.hpp"

#include <utility>

namespace composi {

/// The root of a live tree. After mount(), a state write and a drain() update the tree.
/// The applier must outlive this object.
class Composition {
public:
    Composition(NodeBuilder content,
                Applier &applier)
        : content_(std::move(content)),
          applier_(applier),
          root_(0),
          scope_([this] {
              reconcile(
                 content_.build(),
                 root_,
                 applier_);
          }) {}

    /// Destroys each platform object, and runs each effect cleanup.
    ~Composition() {
        reconcile(
           {},
           root_,
           applier_);
    }

    Composition(Composition const &) = delete;
    Composition &operator=(Composition const &) = delete;

    /// Builds the tree for the first time.
    void mount() {
        scope_.run();
    }

    Instance &root() {
        return root_;
    }

private:
    NodeBuilder content_;
    Applier &applier_;
    Instance root_;
    Scope scope_; // last, because its body uses the members above
};

} // namespace composi

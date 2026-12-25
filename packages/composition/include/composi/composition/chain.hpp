#pragma once

#include "composi/composition/build_context.hpp"
#include "composi/composition/node.hpp"

#include <utility>

namespace composi {

/// A declared node that can still take modifiers: `Window("main") | effect([] { ... })`.
/// The last Chain of the expression adds the node to the current BuildContext when it dies.
class Chain {
public:
    /// A modifier takes the key of the node that it wraps, because the reconciler reads the outermost key.
    explicit Chain(NodePtr node)
        : node_(std::move(node)) {
        if (node_ && node_->inner && !node_->key.has_value()) {
            node_->key = node_->inner->key;
        }
    }

    ~Chain() {
        if (node_) {
            BuildContext::emit(std::move(node_));
        }
    }

    Chain(Chain &&other) noexcept = default; // a moved-from shared_ptr is null, so only one Chain emits
    Chain &operator=(Chain &&) = delete;
    Chain(Chain const &) = delete;
    Chain &operator=(Chain const &) = delete;

    /// Takes the node out, so that this Chain does not emit it.
    NodePtr release() && {
        return std::move(node_);
    }

private:
    NodePtr node_;
};

/// Puts `modifier` around the node of `chain`. Use it to write an operator|.
inline Chain wrap(Chain chain,
                  NodePtr modifier) {
    modifier->inner = std::move(chain).release();
    return Chain{std::move(modifier)};
}

} // namespace composi

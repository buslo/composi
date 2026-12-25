#pragma once

#include "composi/composition/applier.hpp"
#include "composi/composition/instance.hpp"
#include "composi/composition/node.hpp"

namespace composi {

/// Changes the children of `parent` to match `next`, and calls `applier` for each difference.
/// A node matches an old child of the same type with the same key.
/// Without a key, the first node of a type matches the first old child of that type, and so on.
void reconcile(NodeList const &next,
               Instance &parent,
               Applier &applier,
               PlatformHandle parent_handle = nullptr);

} // namespace composi

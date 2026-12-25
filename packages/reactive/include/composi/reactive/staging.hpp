#pragma once

namespace composi {

/// Commits the staged writes, and queues the scopes that read a changed cell. drain() calls it.
void commit_staged();

} // namespace composi

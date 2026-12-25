#include "composi/reactive/staging.hpp"

#include "runtime.hpp"

#include "composi/reactive/cell.hpp"

#include <utility>
#include <vector>

namespace composi {

void commit_staged() {
    std::vector<CellBase *> const batch = std::exchange(detail::runtime().staged, {});
    for (CellBase *cell : batch) {
        cell->staged_ = false;
        if (cell->commit_pending()) {
            cell->invalidate();
        }
    }
}

} // namespace composi

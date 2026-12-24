#include "compose/reactive/staging.hpp"

#include "runtime.hpp"

#include "compose/reactive/cell.hpp"

#include <utility>
#include <vector>

namespace compose {

void commit_staged() {
    std::vector<CellBase *> const batch = std::exchange(detail::runtime().staged, {});
    for (CellBase *cell : batch) {
        cell->staged_ = false;
        if (cell->commit_pending()) {
            cell->invalidate();
        }
    }
}

} // namespace compose

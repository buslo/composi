#include "composi/reactive/cell.hpp"

#include "runtime.hpp"

#include "composi/reactive/scope.hpp"

#include <algorithm>
#include <vector>

namespace composi {

CellBase::~CellBase() {
    for (Scope *scope : subscribers_) {
        std::erase(scope->reads_, this);
    }
    if (staged_) {
        std::erase(detail::runtime().staged, this);
    }
}

void CellBase::record_read() {
    Scope *scope = detail::runtime().current;
    if (scope == nullptr || std::ranges::contains(subscribers_, scope)) {
        return;
    }
    subscribers_.push_back(scope);
    scope->reads_.push_back(this);
}

void CellBase::invalidate() {
    for (Scope *scope : subscribers_) {
        detail::enqueue(scope);
    }
}

void CellBase::mark_staged() {
    detail::check_thread();
    if (staged_) {
        return;
    }
    staged_ = true;
    bool const was_idle = detail::runtime().idle();
    detail::runtime().staged.push_back(this);
    detail::wake_driver(was_idle);
}

} // namespace composi

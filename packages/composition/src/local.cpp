#include "composi/composition/local.hpp"

#include <memory>
#include <span>
#include <utility>

namespace composi::detail {
namespace {

thread_local Locals t_locals;

} // namespace

Locals const &current_locals() {
    return t_locals;
}

Locals extend_locals(Locals outer,
                     std::span<LocalValue const> values) {
    for (LocalValue const &value : values) {
        outer = std::make_shared<LocalEntry const>(value, std::move(outer));
    }
    return outer;
}

void const *find_local(void const *local) {
    for (LocalEntry const *entry = t_locals.get(); entry != nullptr; entry = entry->outer.get()) {
        if (entry->binding.local == local) {
            return entry->binding.value.get();
        }
    }
    return nullptr;
}

LocalsScope::LocalsScope(Locals locals)
    : previous_(std::exchange(t_locals, std::move(locals))) {}
LocalsScope::~LocalsScope() {
    t_locals = std::move(previous_);
}

} // namespace composi::detail

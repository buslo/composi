#include "composi/reactive/scope.hpp"

#include "runtime.hpp"

#include "composi/reactive/cell.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <source_location>
#include <utility>
#include <vector>

namespace composi {

detail::CurrentScope::CurrentScope(Scope *scope)
    : previous_(std::exchange(
         runtime().current,
         scope)) {}
detail::CurrentScope::~CurrentScope() {
    runtime().current = previous_;
}

Scope::Scope(std::function<void()> body)
    : body_(std::move(body)) {}

Scope::~Scope() {
    run_cleanup();
    clear_reads();
    detail::remove_from_all_queues(this);
    for (auto &[key, slot] : slots_) {
        if (slot) {
            slot->stop();
        }
    }
}

Scope *Scope::current() {
    return detail::runtime().current;
}

void Scope::run() {
    detail::check_thread();
    run_cleanup();
    clear_reads();
    occurrences_.clear();
    visited_.clear();
    group_path_.clear();
    if (body_) {
        detail::CurrentScope current(this);
        body_();
    }
    sweep_unvisited_slots();
}

void Scope::stash_cleanup(std::function<void()> cleanup) {
    if (cleanup) {
        cleanup_ = std::move(cleanup);
    }
}

void Scope::run_cleanup() {
    if (auto cleanup = std::exchange(cleanup_, nullptr)) {
        detail::CurrentScope none(nullptr); // a read in a cleanup must not subscribe the scope that causes it
        cleanup();
    }
}

void Scope::clear_reads() {
    for (CellBase *cell : reads_) {
        std::erase(cell->subscribers_, this);
    }
    reads_.clear();
}

std::vector<Scope *> Scope::producers() const {
    std::vector<Scope *> producers;
    for (CellBase *cell : reads_) {
        if (Scope *producer = cell->producer()) {
            producers.push_back(producer);
        }
    }
    return producers;
}

void Scope::push_group(std::size_t id_hash) {
    group_path_.push_back(id_hash);
}

void Scope::pop_group() {
    group_path_.pop_back();
}

std::unique_ptr<SlotValue> &Scope::remember_slot(std::source_location const &site) {
    CallSite call_site{
        group_path_,
        reinterpret_cast<std::uintptr_t>(site.file_name()),
        site.line(),
        site.column(),
    };
    int const occurrence = occurrences_[call_site]++;
    SlotKey key{std::move(call_site), occurrence};
    visited_.insert(key);
    return slots_[std::move(key)];
}

void Scope::sweep_unvisited_slots() {
    auto const unvisited = [this](auto const &entry) {
        return !visited_.contains(entry.first);
    };
    for (auto &entry : slots_) {
        if (entry.second && unvisited(entry)) {
            entry.second->stop();
        }
    }
    std::erase_if(slots_, unvisited);
}

} // namespace composi

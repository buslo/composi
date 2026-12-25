// The lifetime of a cell when its scope dies.
#include "composi/reactive/remember.hpp"
#include "composi/reactive/scope.hpp"
#include "composi/reactive/staging.hpp"
#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <optional>

using composi::commit_staged;
using composi::Scope;
using composi::State;

namespace {

// A value type whose destruction increments a counter, so a test can observe exactly WHEN the
// owning StateCell is freed. Equality-comparable (State<T>'s write gate requires it).
int g_live = 0; // live DtorObserver instances
struct DtorObserver {
    int tag = 0;
    DtorObserver() {
        ++g_live;
    }
    explicit DtorObserver(int t)
        : tag(t) {
        ++g_live;
    }
    DtorObserver(DtorObserver const &o)
        : tag(o.tag) {
        ++g_live;
    }
    DtorObserver(DtorObserver &&o) noexcept
        : tag(o.tag) {
        ++g_live;
    }
    DtorObserver &operator=(DtorObserver const &) = default;
    DtorObserver &operator=(DtorObserver &&) = default;
    ~DtorObserver() {
        --g_live;
    }
    bool operator==(DtorObserver const &o) const {
        return tag == o.tag;
    }
};

} // namespace

// A cell NOT staged when its scope dies is freed immediately (the common, fast path).
TEST(Teardown, NonStagedCellFreedWithScope) {
    g_live = 0;
    {
        Scope scope([] {
            State{DtorObserver{1}};
        });
        scope.run();          // creates the cell in the scope's slot
        EXPECT_EQ(g_live, 1); // one live cell value
    } // ~Scope: not staged -> freed immediately
    EXPECT_EQ(g_live, 0) << "a non-staged cell is freed when its scope dies";
}

// A staged cell leaves the staged set when it dies, so the next commit does not touch it.
TEST(Teardown, StagedCellFreedWithScope) {
    g_live = 0;
    {
        Scope scope([] {
            State s{DtorObserver{7}};
            s = DtorObserver{8};
        });
        scope.run();
        EXPECT_GT(g_live, 0);
    }
    EXPECT_EQ(g_live, 0);
    commit_staged();
}

// A copy of the State keeps the cell alive, so a late callback can still write to it.
TEST(Teardown, StateOutlivesItsScope) {
    std::optional<State<int>> kept;
    {
        Scope scope([&] {
            kept.emplace(State{1});
        });
        scope.run();
    }
    *kept = 2;
    commit_staged();
    EXPECT_EQ(kept->peek(), 2);
}

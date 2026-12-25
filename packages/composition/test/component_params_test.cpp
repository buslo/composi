#include "composi/composition/component.hpp"
#include "composi/composition/composition.hpp"
#include "composi/composition/node_builder.hpp"
#include "composi/reactive/drain.hpp"
#include "composi/reactive/remember.hpp"
#include "composi/reactive/state.hpp"

#include "support/recording_applier.hpp"

#include <gtest/gtest.h>

#include <map>
#include <optional>
#include <vector>

using composi::Component;
using composi::Composition;
using composi::drain;
using composi::Keyed;
using composi::NodeBuilder;
using composi::State;
using composi::test_support::RecordingApplier;

namespace {

// Typed component parameters:
// `Component c([](State<int> v) {...})` deduces Component<State<int>> (CTAD off the
// lambda's operator()), and `c(state)` binds the arg into the emitted node body — every
// recompose of that scope re-runs the body with the bound handles.

// The body sees the typed arg; the bound State shares the caller's cell (a write through
// either side is visible to the other); a recompose re-runs the body with the SAME bound
// args and observes the new value.
TEST(ComponentParams, TypedArgSharedCellAndRecompose) {
    RecordingApplier ap;
    State<int> value{5};
    std::vector<int> seen;
    std::optional<State<int>> captured; // the body exports a COPY of its param handle

    Component reader([&](State<int> v) {
        seen.push_back(*v); // tracked read -> this component's scope recomposes on writes
        captured.emplace(v);
    });

    auto screen = Component([&] {
        reader(value);
    });
    NodeBuilder body([&] {
        screen();
    });
    Composition comp(body, ap);

    comp.mount();
    ASSERT_EQ(seen, (std::vector<int>{5}));

    *captured = 9; // write through the EXPORTED param handle -> same cell as `value`
    drain();
    EXPECT_EQ(seen, (std::vector<int>{5, 9})); // body re-ran with the bound arg, new value
    EXPECT_EQ(*value, 9);                      // and the caller's handle sees the write
}

// Keyed(id, c, args...): instances keep their per-instance State slots across a
// reorder. Each instance seeds its local slot from a monotonically increasing counter at
// SLOT CREATION; if identity were positional (no keys) a reorder would hand instance 2
// instance 1's slot. Also exercises a plain-value param (the id) beside a State param.
TEST(ComponentParams, KeyedWithArgsPreservesSlotsAcrossReorder) {
    RecordingApplier ap;
    State<std::vector<int>> ids{{1, 2}};
    int next_seed = 100;
    std::map<int, int> seen; // id -> its local slot's value this build

    Component item([&](int id, State<std::vector<int>> deps) {
        (void) deps;
        State local{next_seed++}; // seeded once per reconcile slot
        seen[id] = *local;
    });

    auto screen = Component([&] {
        for (int id : *ids) {
            Keyed(
               id,
               item,
               id,
               ids);
        }
    });
    NodeBuilder body([&] {
        screen();
    });
    Composition comp(body, ap);

    comp.mount();
    ASSERT_EQ(seen.at(1), 100);
    ASSERT_EQ(seen.at(2), 101);

    seen.clear();
    ids = std::vector<int>{2, 1}; // reorder -> recompose
    drain();
    EXPECT_EQ(seen.at(2), 101); // keyed: each id kept ITS slot (positional would swap seeds)
    EXPECT_EQ(seen.at(1), 100);
}

} // namespace

// The identity of a component: the place of its call, not its position among its siblings.
#include "composi/composition/component.hpp"
#include "composi/composition/composition.hpp"
#include "composi/composition/effect.hpp"
#include "composi/reactive/drain.hpp"
#include "composi/reactive/effect.hpp"
#include "composi/reactive/remember.hpp"
#include "composi/reactive/state.hpp"

#include "support/recording_applier.hpp"
#include "support/widgets.hpp"

#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <vector>

using composi::Component;
using composi::Composition;
using composi::drain;
using composi::Effect;
using composi::effect;
using composi::Keyed;
using composi::NodeBuilder;
using composi::State;
using composi::test_support::Box;
using composi::test_support::RecordingApplier;

namespace {

using Log = std::vector<std::string>;

/// A component with one local State, which the test can write and read.
struct Counter {
    std::optional<State<int>> state;
    int seen = -1;
    Component<> component{[this] {
        State count{0};
        state.emplace(count);
        seen = *count;
    }};
};

} // namespace

TEST(ComponentIdentity, ASiblingThatDisappearsDoesNotResetTheState) {
    RecordingApplier ap;
    State<bool> show{true};
    Counter counter;
    Component header([] {
        Box();
    });
    Composition comp(
       [&] {
           if (*show) {
               header();
           }
           counter.component();
       },
       ap);
    comp.mount();
    *counter.state = 5;
    drain();
    show = false;
    drain();
    EXPECT_EQ(counter.seen, 5);
    show = true;
    drain();
    EXPECT_EQ(counter.seen, 5);
}

TEST(ComponentIdentity, AContainerThatDisappearsDoesNotResetTheStateInTheNextOne) {
    RecordingApplier ap;
    State<bool> show{true};
    Counter counter;
    Composition comp(
       [&] {
           if (*show) {
               Box([] {});
           }
           Box([&] {
               counter.component();
           });
       },
       ap);
    comp.mount();
    *counter.state = 5;
    drain();
    show = false;
    drain();
    EXPECT_EQ(counter.seen, 5);
}

TEST(ComponentIdentity, TheOtherBranchStartsItsOwnEffects) {
    RecordingApplier ap;
    State<bool> first{true};
    Log log;
    auto const logged = [&log](std::string name) {
        return [&log, name] {
            log.push_back("start " + name);
            return [&log, name] {
                log.push_back("stop " + name);
            };
        };
    };
    Component a([&] {
        Box() | effect(logged("a"));
    });
    Component b([&] {
        Box() | effect(logged("b"));
    });
    Composition comp(
       [&] {
           if (*first) {
               a();
           } else {
               b();
           }
       },
       ap);
    comp.mount();
    first = false;
    drain();
    EXPECT_EQ(log, (Log{
                       "start a",
                       "stop a",
                       "start b",
                   }));
}

TEST(ComponentIdentity, OneCallWithADifferentComponentReplacesIt) {
    RecordingApplier ap;
    State<bool> first{true};
    Component a([] {
        Box();
    });
    Component b([] {
        Box();
    });
    Composition comp(
       [&] {
           (*first ? a : b)();
       },
       ap);
    comp.mount();
    ap.clear();
    first = false;
    drain();
    EXPECT_EQ(ap.count('c'), 1);
    EXPECT_EQ(ap.count('d'), 1);
}

TEST(ComponentIdentity, AnEffectModifierGetsANewParameter) {
    RecordingApplier ap;
    State<int> id{1};
    std::vector<int> seen;
    Component item([&](int value) {
        Box() | effect(value, [&seen, value] {
            seen.push_back(value);
        });
    });
    State<int> other{0};
    Composition comp(
       [&] {
           (void) *other;
           item(*id);
       },
       ap);
    comp.mount();
    other = 1;
    drain();
    EXPECT_EQ(seen, (std::vector<int>{1}));
    id = 2;
    drain();
    EXPECT_EQ(seen, (std::vector<int>{1, 2}));
}

TEST(ComponentIdentity, AComponentPlacesItsChildren) {
    RecordingApplier ap;
    Component card([](NodeBuilder content) {
        Box([=] {
            content();
        });
    });
    Composition comp(
       [&] {
           card([] {
               Box();
           });
       },
       ap);
    comp.mount();
    ASSERT_EQ(ap.count('c'), 2);
    EXPECT_EQ(ap.ops[1].parent, ap.ops[0].handle);
}

TEST(Arrange, KeepsTheDeclarationOrderThroughComponents) {
    RecordingApplier ap;
    State<bool> show{false};
    Component middle([&] {
        if (*show) {
            Box();
        }
    });
    Composition comp(
       [&] {
           Box("a");
           middle();
           Box("c");
       },
       ap);
    comp.mount();
    auto const before = ap.order.at(nullptr);
    ASSERT_EQ(before.size(), 2u);

    ap.clear();
    show = true; // runs only the middle component
    drain();
    ASSERT_EQ(ap.ops.size(), 1u);
    EXPECT_EQ(
       ap.order.at(nullptr),
       (std::vector<composi::PlatformHandle>{
           before[0],
           ap.ops[0].handle,
           before[1],
       }));
}

TEST(Arrange, FollowsAKeyedReorder) {
    RecordingApplier ap;
    State<std::vector<int>> ids{{1, 2, 3}};
    Component row([](int) {
        Box();
    });
    Composition comp(
       [&] {
           for (int id : *ids) {
               Keyed(
                  id,
                  row,
                  id);
           }
       },
       ap);
    comp.mount();
    auto const before = ap.order.at(nullptr);
    ids = std::vector<int>{3, 1, 2};
    drain();
    EXPECT_EQ(ap.count('c'), 3);
    EXPECT_EQ(
       ap.order.at(nullptr),
       (std::vector<composi::PlatformHandle>{
           before[2],
           before[0],
           before[1],
       }));
}

TEST(CompositionTeardown, DestroysEachObjectAndRunsEachCleanup) {
    RecordingApplier ap;
    std::string seen;
    {
        Composition comp(
           [&] {
               State state{std::string(40, 'x')};
               Component child([&seen, state] {
                   Effect([&seen, state] {
                       return [&seen, state] {
                           seen = state.peek();
                       };
                   });
               });
               Box([=] {
                   child();
               });
           },
           ap);
        comp.mount();
    }
    EXPECT_EQ(ap.count('c'), 1);
    EXPECT_EQ(ap.count('d'), 1);
    EXPECT_EQ(seen, std::string(40, 'x'));
}

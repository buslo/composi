#include "compose/reactive/binding.hpp"
#include "compose/reactive/derived.hpp"
#include "compose/reactive/state.hpp"

#include <gtest/gtest.h>

using compose::Binding;
using compose::Derived;
using compose::derived;
using compose::State;

namespace {

// Stand-in for the two-overload modifier convention `M(T)` / `M(Binding<T>)`. Which path a
// call lands on is decided purely by overload resolution on the argument type — the same rule
// every attribute modifier (WindowSize, Translate, ...) will share.
enum class Path { Value,
                  Binding };

Path which(int) { return Path::Value; } // value: static / coarse
Path which(Binding<int> b) { return b.reactive() ? Path::Binding : Path::Value; }

} // namespace

TEST(Overload, SnapshotPicksValue) {
    State<int> s{3};
    EXPECT_EQ(which(*s), Path::Value); // *state = snapshot -> value overload (coarse)
}

TEST(Overload, LiteralPicksValue) {
    EXPECT_EQ(which(42), Path::Value); // a plain T -> value overload
}

TEST(Overload, SignalPicksBinding) {
    State<int> s{3};
    EXPECT_EQ(which(s), Path::Binding); // a live signal -> binding overload (fine-grained)
}

TEST(Overload, DerivedPicksBinding) {
    State<int> s{3};
    Derived<int> d = derived([&] { return *s + 1; });
    EXPECT_EQ(which(d), Path::Binding); // a derived signal -> binding overload
}

TEST(Overload, ClosurePicksBinding) {
    State<int> s{3};
    EXPECT_EQ(which([s = s] { return *s; }), Path::Binding); // a closure -> binding overload
}

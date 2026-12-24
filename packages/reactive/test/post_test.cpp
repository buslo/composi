// post(): another thread gives work to the UI thread.
#include "compose/reactive/drain.hpp"
#include "compose/reactive/scope.hpp"
#include "compose/reactive/state.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <thread>

using compose::drain;
using compose::post;
using compose::Scope;
using compose::set_recompose_listener;
using compose::State;

TEST(Post, WriteFromAnotherThreadArrivesInTheNextDrain) {
    State<int> n{0};
    int seen = -1;
    Scope scope([&] { seen = *n; });
    scope.run();

    std::thread([&] { post([&] { n = 5; }); }).join();
    EXPECT_EQ(seen, 0);
    drain();
    EXPECT_EQ(seen, 5);
}

TEST(Post, EachTaskReadsTheResultOfTheTaskBefore) {
    State<int> n{0};
    for (int i = 0; i < 3; ++i) {
        post([&] { n = *n + 1; });
    }
    drain();
    EXPECT_EQ(*n, 3);
}

TEST(Post, WakesTheDriverOncePerBatch) {
    std::atomic<int> wakes = 0;
    set_recompose_listener([&] { ++wakes; });
    std::thread([] {
        post([] {});
        post([] {});
    }).join();
    EXPECT_EQ(wakes, 1);
    drain();
    post([] {});
    EXPECT_EQ(wakes, 2);
    drain();
    set_recompose_listener({});
}

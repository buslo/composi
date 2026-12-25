// post(): another thread gives work to the UI thread.
#include "composi/reactive/drain.hpp"
#include "composi/reactive/scope.hpp"
#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <thread>

using composi::drain;
using composi::post;
using composi::Scope;
using composi::set_recompose_listener;
using composi::State;

TEST(Post, WriteFromAnotherThreadArrivesInTheNextDrain) {
    State<int> n{0};
    int seen = -1;
    Scope scope([&] {
        seen = *n;
    });
    scope.run();

    std::thread([&] {
        post([&] {
            n = 5;
        });
    }).join();
    EXPECT_EQ(seen, 0);
    drain();
    EXPECT_EQ(seen, 5);
}

TEST(Post, EachTaskReadsTheResultOfTheTaskBefore) {
    State<int> n{0};
    for (int i = 0; i < 3; ++i) {
        post([&] {
            n = *n + 1;
        });
    }
    drain();
    EXPECT_EQ(*n, 3);
}

TEST(Post, WakesTheDriverOncePerBatch) {
    std::atomic<int> wakes = 0;
    set_recompose_listener([&] {
        ++wakes;
    });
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

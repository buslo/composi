#include "composi/query/query.hpp"

#include "composi/composition/applier.hpp"
#include "composi/composition/component.hpp"
#include "composi/composition/composition.hpp"
#include "composi/reactive/drain.hpp"
#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <functional>
#include <future>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

using namespace composi;
using namespace std::chrono_literals;

namespace {

/// The tests have no platform objects.
struct NoApplier : Applier {
    PlatformHandle create(Node const &, PlatformHandle) override { return this; }
    void update(PlatformHandle, Node const &) override {}
    void destroy(PlatformHandle) override {}
    void arrange(PlatformHandle, std::span<PlatformHandle const>) override {}
};

struct App {
    NoApplier applier;
    Composition composition;
    App(QueryClient client, std::function<void()> body) : composition([=] { ProvideQueries(client, Component(body)); }, applier) {
        composition.mount();
        drain();
    }
};

struct Error : std::runtime_error {
    int code;
    explicit Error(int c) : std::runtime_error("code " + std::to_string(c)), code(c) {}
};

struct Api {
    std::atomic<int> calls = 0;
    std::atomic<bool> stopped = false;
    std::atomic<std::thread::id> thread;
};

/// Its value is fresh for the whole test.
struct Square {
    static constexpr std::chrono::hours stale_time{1};
    static int run(Api &api, int const &input, std::stop_token) {
        ++api.calls;
        api.thread = std::this_thread::get_id();
        if (input < 0) {
            throw Error(input);
        }
        return input * input;
    }
};

struct Old {
    static constexpr std::chrono::seconds stale_time{0};
    static QueryKey key(int const &input) { return QueryKey{"old", input}; }
    static int run(Api &, int const &, std::stop_token) { return 0; }
};

struct Names {
    static std::vector<std::string> run(Api &, std::stop_token) { return {}; }
};

struct Forever {
    static int run(Api &api, int const &, std::stop_token stop) {
        ++api.calls;
        while (!stop.stop_requested()) {
            std::this_thread::sleep_for(1ms);
        }
        api.stopped = true;
        return 1;
    }
};

/// Drains until `done`, as an app does when a thread calls post().
bool wait_for(std::function<bool()> const &done) {
    for (int i = 0; i < 2000; ++i) {
        drain();
        if (done()) {
            return true;
        }
        std::this_thread::sleep_for(1ms);
    }
    return false;
}

template <class M>
std::string look(Query<M> const &query) {
    std::string seen = "nothing";
    query.match({
        {when::failure, [&](Failure const &failure) { seen = failure.message(); }},
        {when::value, [&](auto const &value) { seen = std::to_string(value); }},
        {when::loading, [&] { seen = "loading"; }},
    });
    return seen + (query.is_loading() ? "+" : "");
}

} // namespace

TEST(QueryKey, StartsWithAShorterKey) {
    EXPECT_TRUE((QueryKey{"mails", 1, true}.starts_with(QueryKey{std::string("mails"), std::size_t{1}})));
    EXPECT_FALSE((QueryKey{"mails", 1}.starts_with(QueryKey{"mails", 2})));
    EXPECT_FALSE((QueryKey{"mails"}.starts_with(QueryKey{"mails", 2})));
    EXPECT_EQ(QueryKey::of<Square>(), QueryKey::of<Square>());
    EXPECT_NE(QueryKey::of<Square>(), QueryKey::of<Old>());
    EXPECT_TRUE(QueryKey::of<Square>(3).starts_with(QueryKey::of<Square>()));
}

TEST(Query, LoadsOnAnotherThread) {
    auto const api = std::make_shared<Api>();
    std::vector<std::string> seen;
    App app(QueryClient{api}, [&] { seen.push_back(look(Query<Square>{4})); });
    EXPECT_TRUE(seen.front().starts_with("loading"));
    EXPECT_TRUE(wait_for([&] { return seen.back() == "16"; }));
    EXPECT_NE(api->thread.load(), std::this_thread::get_id());
}

TEST(Query, AnErrorKeepsItsTypeAndReloadTriesAgain) {
    QueryClient const client;
    bool works = false;
    client.mock<Square>([&](int input) { return works ? input : throw Error(7); });
    std::string seen;
    std::optional<Query<Square>> query;
    App app(client, [&] {
        query.emplace(4);
        seen = look(*query);
    });
    EXPECT_EQ(seen, "code 7");
    EXPECT_EQ(query->failure()->as<Error>()->code, 7);
    EXPECT_FALSE(query->failure()->as<std::logic_error>());

    works = true;
    std::function<void()> const action = query->reload; // for a Button
    action();
    drain();
    EXPECT_EQ(seen, "4");
    works = false;
    action();
    drain();
    EXPECT_EQ(seen, "code 7");
    EXPECT_EQ(*query->value(), 4);
    query.reset();
}

TEST(Query, ComponentsShareOneRequestAndTheCache) {
    QueryClient const client;
    int calls = 0;
    client.mock<Square>([&](int input) { ++calls; return input; });
    State both{true};
    State shown{true};
    std::string first;
    std::string second;
    App app(client, [&] {
        if (*shown) {
            first = look(Query<Square>{1});
        }
        if (*both) {
            second = look(Query<Square>{1});
        }
    });
    EXPECT_EQ(first + second, "11");
    EXPECT_EQ(calls, 1);
    shown = false;
    both = false;
    drain();
    first = "";
    shown = true;
    drain();
    EXPECT_EQ(first, "1");
    EXPECT_EQ(calls, 1);
}

TEST(Query, ANewInputLoads) {
    QueryClient const client;
    client.mock<Square>([](int input) { return input; });
    State input{1};
    std::vector<std::string> plain;
    std::vector<std::string> kept;
    App app(client, [&] {
        plain.push_back(look(Query<Square>{*input}));
        kept.push_back(look(Query<Square>(*input, {.keep_previous = true})));
    });
    plain.clear();
    kept.clear();
    input = 2;
    drain();
    EXPECT_EQ(plain.front().substr(0, 7), "loading");
    EXPECT_EQ(plain.back(), "2");
    EXPECT_EQ(kept.front().substr(0, 1), "1");
    EXPECT_EQ(kept.back(), "2");
}

TEST(Query, AnInvalidKeyLoadsTheVisibleValuesAgain) {
    QueryClient const client;
    int calls = 0;
    client.mock<Old>([&](int input) { ++calls; return input * 10 + calls; });
    std::string seen;
    App app(client, [&] { seen = look(Query<Old>{1}); });
    EXPECT_EQ(seen, "11");
    client.invalidate({QueryKey{"old", 2}, QueryKey{"other"}});
    drain();
    EXPECT_EQ(seen, "11");
    client.invalidate({QueryKey{"old"}});
    drain();
    EXPECT_EQ(seen, "12");
}

TEST(Query, AnInvalidKeyDuringALoadLoadsOneMoreTime) {
    QueryClient const client;
    int calls = 0;
    client.mock<Square>([&](int) {
        if (++calls == 1) {
            client.invalidate({QueryKey::of<Square>()});
        }
        return calls;
    });
    std::string seen;
    App app(client, [&] { seen = look(Query<Square>{1}); });
    EXPECT_EQ(seen, "2");
    EXPECT_EQ(calls, 2);
}

TEST(Query, AnEqualValueDoesNotRunTheReaders) {
    QueryClient const client;
    client.mock<Square>([](int input) { return input; });
    int runs = 0;
    App app(client, [&] {
        ++runs;
        Query<Square> const query{1};
        query.match({{when::value, [](int) {}}});
    });
    runs = 0;
    client.invalidate({QueryKey::of<Square>()});
    drain();
    EXPECT_EQ(runs, 0);
}

TEST(Query, StopsWhenNoComponentNeedsIt) {
    auto const api = std::make_shared<Api>();
    State shown{true};
    State other{false};
    App app(QueryClient{api}, [&] {
        if (*shown) {
            Query<Forever> const query{1};
        }
        if (*other) {
            Query<Forever> const query{1};
        }
    });
    ASSERT_TRUE(wait_for([&] { return api->calls == 1; }));
    shown = false; // the other one takes over
    other = true;
    drain();
    std::this_thread::sleep_for(5ms);
    EXPECT_FALSE(api->stopped);
    other = false;
    drain();
    EXPECT_TRUE(wait_for([&] { return api->stopped.load(); }));
    EXPECT_EQ(api->calls, 1);
}

TEST(Query, AnotherClientStartsAgain) {
    QueryClient const first;
    QueryClient const second;
    first.mock<Square>([](int) { return 1; });
    second.mock<Square>([](int) { return 2; });
    State use_first{true};
    std::string seen;
    NoApplier applier;
    Component const body([&] { seen = look(Query<Square>{1}); });
    Composition composition([&] { ProvideQueries(*use_first ? first : second, [&] { body(); }); }, applier);
    composition.mount();
    drain();
    EXPECT_EQ(seen, "1");
    use_first = false;
    drain();
    EXPECT_EQ(seen, "2");
}

TEST(Query, AMethodCanHaveNoInput) {
    QueryClient const client;
    std::vector<std::string> names;
    client.mock<Names>([&] { return names; });
    std::string seen;
    App app(client, [&] {
        Query<Names> const query;
        query.match({
            {when::value, [&](auto const &all) { seen = all.front(); }},
            {when::empty, [&] { seen = "empty"; }},
        });
    });
    EXPECT_EQ(seen, "empty");
    names = {"Ada"};
    client.invalidate({QueryKey::of<Names>()});
    drain();
    EXPECT_EQ(seen, "Ada");
}

TEST(QueryClient, PreloadsAValue) {
    QueryClient const client;
    int calls = 0;
    client.mock<Square>([&](int input) { ++calls; return input; });
    client.preload<Square>(3);
    drain();
    client.preload<Square>(3);
    drain();
    std::vector<std::string> seen;
    App app(client, [&] { seen.push_back(look(Query<Square>{3})); });
    EXPECT_EQ(seen, std::vector<std::string>{"3"});
    EXPECT_EQ(calls, 1);
}

TEST(Query, FindsAWrongUse) {
    NoApplier applier;
    Composition alone([] { Query<Square> const query{1}; }, applier);
    EXPECT_THROW(alone.mount(), std::logic_error);

    QueryClient const client; // no session and no mock
    Composition mocks([=] { ProvideQueries(client, [] { Query<Square> const query{1}; }); }, applier);
    EXPECT_THROW(mocks.mount(), std::logic_error);

    client.mock<Square>([](int input) { return input; });
    Composition twice([=] { ProvideQueries(client, [] { Query<Square>{1}.match({{when::loading, [] {}}, {when::loading, [] {}}}); }); }, applier);
    EXPECT_THROW(twice.mount(), std::logic_error);
    drain();
}

#include "composi/query/mutation.hpp"
#include "composi/query/paged_query.hpp"
#include "composi/query/preload.hpp"
#include "composi/query/query.hpp"

#include "composi/composition/applier.hpp"
#include "composi/composition/component.hpp"
#include "composi/composition/composition.hpp"
#include "composi/reactive/drain.hpp"
#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <future>
#include <iterator>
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
    PlatformHandle create(Node const &,
                          PlatformHandle) override {
        return this;
    }
    void update(PlatformHandle,
                Node const &) override {}
    void destroy(PlatformHandle) override {}
    void arrange(PlatformHandle,
                 std::span<PlatformHandle const>) override {}
};

struct App {
    NoApplier applier;
    Composition composition;
    App(QueryClient client,
        std::function<void()> body)
        : composition(
             [=] {
                 ProvideQueries(client, Component(body));
             },
             applier) {
        composition.mount();
        drain();
    }
};

struct Error : std::runtime_error {
    int code;
    explicit Error(int c)
        : std::runtime_error("code " + std::to_string(c)),
          code(c) {}
};

struct Api {
    std::atomic<int> calls = 0;
    std::atomic<bool> stopped = false;
    std::atomic<std::thread::id> thread;
};

/// Its value is fresh for the whole test.
struct Square {
    static constexpr std::chrono::hours stale_time{1};
    static int run(Api &api,
                   int const &input,
                   std::stop_token) {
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
    static QueryKey key(int const &input) {
        return QueryKey{"old", input};
    }
    static int run(
       Api &,
       int const &,
       std::stop_token) {
        return 0;
    }
};

struct Names {
    static std::vector<std::string> run(Api &, std::stop_token) {
        return {};
    }
};

/// Writes the value that Old reads.
struct SetOld {
    static std::vector<QueryKey> invalidates(int const &input,
                                             int const &output) {
        return {QueryKey{"old", input + output}};
    }
    static int run(Api &api,
                   int const &input,
                   std::stop_token) {
        std::this_thread::sleep_for(20ms);
        ++api.calls;
        return input;
    }
};

struct Clear {
    static std::vector<QueryKey> invalidates() {
        return {QueryKey{"old"}};
    }
    static void run(Api &api,
                    std::stop_token) {
        ++api.calls;
    }
};

struct Forever {
    static int run(Api &api,
                   int const &,
                   std::stop_token stop) {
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
        {when::failure, [&](Failure const &failure) {
             seen = failure.message();
         }},
        {when::value, [&](auto const &value) {
             seen = std::to_string(value);
         }},
        {when::loading, [&] {
             seen = "loading";
         }},
    });
    return seen + (query.is_loading() ? "+" : "");
}

} // namespace

TEST(QueryKey, StartsWithAShorterKey) {
    EXPECT_TRUE((QueryKey{
        "mails",
        1,
        true,
    }
                    .starts_with(QueryKey{std::string("mails"), std::size_t{1}})));
    EXPECT_FALSE((QueryKey{"mails", 1}.starts_with(QueryKey{"mails", 2})));
    EXPECT_FALSE((QueryKey{"mails"}.starts_with(QueryKey{"mails", 2})));
    EXPECT_EQ(QueryKey::of<Square>(), QueryKey::of<Square>());
    EXPECT_NE(QueryKey::of<Square>(), QueryKey::of<Old>());
    EXPECT_TRUE(QueryKey::of<Square>(3).starts_with(QueryKey::of<Square>()));
}

TEST(Query, LoadsOnAnotherThread) {
    auto const api = std::make_shared<Api>();
    std::vector<std::string> seen;
    App app(QueryClient{api}, [&] {
        seen.push_back(look(Query<Square>{4}));
    });
    EXPECT_TRUE(seen.front().starts_with("loading"));
    EXPECT_TRUE(wait_for([&] {
        return seen.back() == "16";
    }));
    EXPECT_NE(api->thread.load(), std::this_thread::get_id());
}

TEST(Query, AnErrorKeepsItsTypeAndReloadTriesAgain) {
    QueryClient const client;
    bool works = false;
    client.mock<Square>([&](int input) {
        return works ? input : throw Error(7);
    });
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
    client.mock<Square>([&](int input) {
        ++calls;
        return input;
    });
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
    client.mock<Square>([](int input) {
        return input;
    });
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
    client.mock<Old>([&](int input) {
        ++calls;
        return input * 10 + calls;
    });
    std::string seen;
    App app(client, [&] {
        seen = look(Query<Old>{1});
    });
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
    App app(client, [&] {
        seen = look(Query<Square>{1});
    });
    EXPECT_EQ(seen, "2");
    EXPECT_EQ(calls, 2);
}

TEST(Query, AnEqualValueDoesNotRunTheReaders) {
    QueryClient const client;
    client.mock<Square>([](int input) {
        return input;
    });
    int runs = 0;
    App app(client, [&] {
        ++runs;
        Query<Square> const query{1};
        query.match({
            {when::value, [](int) {}},
        });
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
    ASSERT_TRUE(wait_for([&] {
        return api->calls == 1;
    }));
    shown = false; // the other one takes over
    other = true;
    drain();
    std::this_thread::sleep_for(5ms);
    EXPECT_FALSE(api->stopped);
    other = false;
    drain();
    EXPECT_TRUE(wait_for([&] {
        return api->stopped.load();
    }));
    EXPECT_EQ(api->calls, 1);
}

TEST(Query, AnotherClientStartsAgain) {
    QueryClient const first;
    QueryClient const second;
    first.mock<Square>([](int) {
        return 1;
    });
    second.mock<Square>([](int) {
        return 2;
    });
    State use_first{true};
    std::string seen;
    NoApplier applier;
    Component const body([&] {
        seen = look(Query<Square>{1});
    });
    Composition composition(
       [&] {
           ProvideQueries(*use_first ? first : second, [&] {
               body();
           });
       },
       applier);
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
    client.mock<Names>([&] {
        return names;
    });
    std::string seen;
    App app(client, [&] {
        Query<Names> const query;
        query.match({
            {when::value, [&](auto const &all) {
                 seen = all.front();
             }},
            {when::empty, [&] {
                 seen = "empty";
             }},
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
    client.mock<Square>([&](int input) {
        ++calls;
        return input;
    });
    client.preload<Square>(3);
    drain();
    client.preload<Square>(3);
    drain();
    std::vector<std::string> seen;
    App app(client, [&] {
        seen.push_back(look(Query<Square>{3}));
    });
    EXPECT_EQ(seen, std::vector<std::string>{"3"});
    EXPECT_EQ(calls, 1);
}

namespace {

/// The value is a text with a version, and "bad" cannot be read again.
struct Saved {
    static int run(Api &api,
                   int const &input,
                   std::stop_token) {
        ++api.calls;
        return input;
    }
    static std::string save(int const &value) {
        return "v" + std::to_string(value);
    }
    static int restore(std::string const &text) {
        if (!text.starts_with("v")) {
            throw std::runtime_error("another version");
        }
        return std::stoi(text.substr(1));
    }
};

struct SavedPages {
    struct Input {
        std::string search;
        int start = 0;
        bool operator==(Input const &) const = default;
    };
    struct Item {
        int id = 0;
        bool operator==(Item const &) const = default;
    };
    static std::vector<Item> run(Api &,
                                 Input const &input,
                                 std::stop_token) {
        return {
            {input.start},
            {input.start + 1},
        };
    }
    static std::optional<Input> next(Input const &input,
                                     std::vector<Item> const &) {
        return Input{input.search, input.start + 2};
    }
    static std::string save(std::vector<Item> const &page) {
        return std::to_string(page.at(0).id);
    }
    static std::vector<Item> restore(std::string const &text) {
        return {{std::stoi(text)}};
    }
    static std::string file_name(Input const &input) {
        return input.search.empty() ? "all" : "";
    }
};

/// An empty folder that goes away at the end.
struct Folder {
    std::filesystem::path path = std::filesystem::temp_directory_path() / ("composi_query_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Folder() = default;
    Folder(Folder const &) = delete;
    Folder &operator=(Folder const &) = delete;
    ~Folder() {
        std::filesystem::remove_all(path);
    }
    std::vector<std::filesystem::path> files() const {
        std::vector<std::filesystem::path> found;
        if (std::filesystem::exists(path)) {
            for (auto const &one : std::filesystem::directory_iterator(path)) {
                found.push_back(one.path());
            }
        }
        return found;
    }
    /// One run of an app that shows the value. Returns what it shows.
    std::vector<std::string> run(std::function<int(int)> answer,
                                 int input = 3) const {
        QueryClient const client{
            {.folder = path},
        };
        client.mock<Saved>(std::move(answer));
        std::vector<std::string> seen;
        App const app(client, [&] {
            Query<Saved> const query{input};
            auto const value = query.value();
            seen.push_back((value ? std::to_string(*value) : "nothing") + (query.failure() ? " failed" : ""));
        });
        return seen;
    }
};

} // namespace

TEST(QueryFiles, ShowTheLastValueUntilTheNewOneArrives) {
    Folder const folder;
    EXPECT_EQ(folder.run([](int) {
        return 1;
    }),
              (std::vector<std::string>{"nothing", "1"}));
    EXPECT_EQ(folder.run([](int) {
        return 2;
    }),
              (std::vector<std::string>{"1", "2"}));
    EXPECT_EQ(folder.run([](int) -> int {
        throw std::runtime_error("no server");
    }),
              (std::vector<std::string>{"2", "2 failed"}));
    EXPECT_EQ(folder.run(
                 [](int) {
                     return 5;
                 },
                 4),
              (std::vector<std::string>{"nothing", "5"})); // another input has another file
}

TEST(QueryFiles, LeaveATextThatTheMethodCannotRead) {
    Folder const folder;
    auto const answer = [](int) {
        return 1;
    };
    folder.run(answer);
    ASSERT_EQ(folder.files().size(), 1U);
    std::string text;
    {
        std::ifstream stream(folder.files().at(0), std::ios::binary);
        text.assign(std::istreambuf_iterator<char>(stream), {});
    }
    text.replace(
       text.rfind('v'),
       1,
       "x");
    std::ofstream(folder.files().at(0), std::ios::binary) << text;
    EXPECT_EQ(folder.run(answer), (std::vector<std::string>{"nothing", "1"}));
}

TEST(QueryFiles, HaveTheFirstPageOfAList) {
    Folder const folder;
    auto const read = [&](std::string const &search) {
        QueryClient const client{
            {.folder = folder.path},
        };
        client.mock<SavedPages>([](SavedPages::Input const &input) {
            return std::vector<SavedPages::Item>{
                {input.start},
                {input.start + 1},
            };
        });
        std::vector<std::size_t> seen;
        std::function<void()> more;
        App const app(client, [&] {
            PagedQuery<SavedPages> const list{
                {.search = search},
            };
            seen.push_back(list.value() ? list.value()->size() : 0);
            more = list.load_more;
        });
        more();
        drain();
        return seen;
    };
    EXPECT_EQ(read(""), (std::vector<std::size_t>{0, 2, 4}));
    EXPECT_EQ(read(""), (std::vector<std::size_t>{1, 2, 4})); // `restore` gives one item
    EXPECT_EQ(read("a"), (std::vector<std::size_t>{0, 2, 4}));
    EXPECT_EQ(read("a"), (std::vector<std::size_t>{0, 2, 4})); // an empty file_name
}

TEST(QueryFiles, ClearRemovesOnlyTheFilesOfTheClient) {
    Folder const folder;
    folder.run([](int) {
        return 1;
    });
    std::ofstream(folder.path / "photo.png") << "mine";
    QueryClient const client{
        {.folder = folder.path},
    };
    client.mock<Saved>([](int) {
        return 2;
    });
    App const app(client, [&] {
        Query<Saved> const query{3};
    });
    client.clear();
    client.invalidate({QueryKey::of<Saved>()}); // the component still shows it, but the client writes no file
    drain();
    ASSERT_EQ(folder.files().size(), 1U);
    EXPECT_EQ(folder.files().at(0).filename(), "photo.png");
}

TEST(QueryFiles, TheStartRemovesTheOldestFiles) {
    Folder const folder;
    auto const answer = [](int input) {
        return input;
    };
    folder.run(answer, 1);
    std::filesystem::last_write_time(
       folder.files().at(0),
       std::filesystem::file_time_type::clock::now() - 1h);
    folder.run(answer, 2);
    ASSERT_EQ(folder.files().size(), 2U);
    std::uintmax_t const size = std::filesystem::file_size(folder.files().at(0));
    {
        QueryClient const client{
            {
                .folder = folder.path,
                .max_bytes = size + 1,
            },
        }; // its end waits for the other thread
    }
    EXPECT_EQ(folder.files().size(), 1U);
    EXPECT_EQ(folder.run(answer, 2).front(), "2");
}

TEST(Preload, LoadsForAQueryThatAppearsLater) {
    QueryClient const client;
    int calls = 0;
    client.mock<Square>([&](int input) {
        ++calls;
        return input;
    });
    std::function<void()> preload_it;
    State shown{false};
    std::vector<std::string> seen;
    App app(client, [&] {
        Preload<Square> const preload;
        preload_it = [=] {
            preload(3);
        };
        if (*shown) {
            seen.push_back(look(Query<Square>{3}));
        }
    });
    EXPECT_EQ(calls, 0);
    preload_it();
    shown = true; // the Query takes over the request that runs
    drain();
    EXPECT_EQ(seen.back(), "3");
    EXPECT_EQ(calls, 1);
}

TEST(Preload, LeavesAValueThatAComponentShows) {
    QueryClient const client;
    int calls = 0;
    client.mock<Square>([&](int) -> int {
        ++calls;
        throw std::runtime_error("no server");
    });
    std::vector<std::string> seen;
    App app(client, [&] {
        seen.push_back(look(Query<Square>{3}));
    });
    drain();
    client.preload<Square>(3);
    drain();
    EXPECT_EQ(calls, 1); // the error stays until the user tries again
}

TEST(Query, FindsAWrongUse) {
    NoApplier applier;
    Composition alone(
       [] {
           Query<Square> const query{1};
       },
       applier);
    EXPECT_THROW(alone.mount(), std::logic_error);

    QueryClient const client; // no session and no mock
    Composition mocks(
       [=] {
           ProvideQueries(client, [] {
               Query<Square> const query{1};
           });
       },
       applier);
    EXPECT_THROW(mocks.mount(), std::logic_error);

    client.mock<Square>([](int input) {
        return input;
    });
    Composition twice(
       [=] {
           ProvideQueries(client, [] {
               Query<Square>{1}.match({
                   {when::loading, [] {}},
                   {when::loading, [] {}},
               });
           });
       },
       applier);
    EXPECT_THROW(twice.mount(), std::logic_error);
    drain();
}

TEST(Mutation, LoadsTheQueriesAgainAfterASuccess) {
    QueryClient const client;
    int stored = 1;
    client.mock<Old>([&](int) {
        return stored;
    });
    client.mock<SetOld>([&](int input) {
        stored = input + 6;
        return 0;
    });
    std::string seen;
    std::optional<Mutation<SetOld>> set;
    std::vector<bool> loading;
    App app(client, [&] {
        seen = look(Query<Old>{3});
        set.emplace();
        loading.push_back(set->is_loading());
    });
    EXPECT_EQ(seen, "1");
    int result = -1;
    (*set)(
       3,
       {.on_success = [&](int output) {
           result = output;
       }});
    EXPECT_EQ(result, -1);
    drain();
    EXPECT_EQ(result, 0);
    EXPECT_EQ(seen, "9");
    EXPECT_FALSE(loading.back());
    (*set)(4); // another key
    drain();
    EXPECT_EQ(seen, "9");
    set.reset();
}

TEST(Mutation, AnErrorStaysUntilTheNextCall) {
    QueryClient const client;
    bool works = false;
    client.mock<SetOld>([&](int input) {
        return works ? input : throw Error(input);
    });
    std::optional<Mutation<SetOld>> set;
    std::string shown;
    App app(client, [&] {
        set.emplace();
        shown = set->failure() ? set->failure()->message() : "";
    });
    int code = 0;
    int ends = 0;
    (*set)(
       7,
       {
           .on_success = [&] {
               ++ends;
           },
           .on_error = [&](Failure const &failure) {
               code = failure.as<Error>()->code;
           },
       });
    drain();
    EXPECT_EQ(code, 7);
    EXPECT_EQ(ends, 0);
    EXPECT_EQ(shown, "code 7");
    works = true;
    (*set)(
       7,
       {.on_success = [&] {
           ++ends;
       }}); // without the parameter
    drain();
    EXPECT_EQ(ends, 1);
    EXPECT_EQ(shown, "");
    set.reset();
}

TEST(Mutation, ContinuesWithoutItsComponent) {
    auto const api = std::make_shared<Api>();
    State shown{true};
    std::function<void()> start;
    int result = 0;
    App app(QueryClient{api}, [&] {
        if (*shown) {
            Mutation<SetOld> const set;
            start = [=, &result] {
                set(
                   5,
                   {.on_success = [&](int output) {
                       result = output;
                   }});
            };
        }
    });
    start();
    start = nullptr;
    shown = false;
    drain();
    EXPECT_TRUE(wait_for([&] {
        return result == 5;
    }));
}

TEST(Mutation, TheEndOfTheClientWaitsForIt) {
    auto const api = std::make_shared<Api>();
    {
        std::optional<Mutation<SetOld>> set;
        App app(QueryClient{api}, [&] {
            set.emplace();
        });
        for (int i = 0; i < 12; ++i) {
            (*set)(i);
        }
    }
    EXPECT_EQ(api->calls, 12);
    drain();
}

TEST(Mutation, AMethodCanHaveNoInputAndNoOutput) {
    auto const api = std::make_shared<Api>();
    int ends = 0;
    std::function<void()> clear;
    std::function<void()> clear_and_count;
    App app(QueryClient{api}, [&] {
        Mutation<Clear> const mutation;
        clear = mutation; // for a Button
        clear_and_count = [=, &ends] {
            mutation({.on_success = [&] {
                ++ends;
            }});
        };
    });
    clear();
    clear_and_count();
    EXPECT_TRUE(wait_for([&] {
        return ends == 1 && api->calls == 2;
    }));
}

namespace {

struct Item {
    int id = 0;
    std::string text = {};
    bool operator==(Item const &) const = default;
};

struct After {
    int id = 0;
    bool operator==(After const &) const = default;
};

/// Pages of two items.
struct ListItems {
    static std::vector<Item> run(Api &api,
                                 After const &input,
                                 std::stop_token) {
        ++api.calls;
        std::this_thread::sleep_for(2ms);
        return {
            {input.id + 1},
            {input.id + 2},
        };
    }
    static std::optional<After> next(After const &,
                                     std::vector<Item> const &page) {
        return page.size() == 2 ? std::optional(After{page.back().id}) : std::nullopt;
    }
};

std::string ids(PagedQuery<ListItems> const &list) {
    std::string all;
    if (auto const items = list.value()) {
        for (Item const &item : *items) {
            all += std::to_string(item.id) + item.text;
        }
    }
    return all + (list.has_more() ? "+" : "") + (list.more_failure() ? "!" : "");
}

/// A server with the items 1 to 5.
struct Pages : ::testing::Test {
    QueryClient const client;
    std::vector<Item> stored{
        {1},
        {2},
        {3},
        {4},
        {5},
    };
    int calls = 0;
    bool works = true;
    std::optional<PagedQuery<ListItems>> list;
    std::string seen;
    std::optional<App> app;

    void SetUp() override {
        client.mock<ListItems>([this](After const &input) {
            ++calls;
            if (!works) {
                throw Error(1);
            }
            std::vector<Item> page;
            bool found = input.id == 0;
            for (Item const &item : stored) {
                if (found && page.size() < 2) {
                    page.push_back(item);
                }
                found = found || item.id == input.id;
            }
            return page;
        });
        app.emplace(client, [this] {
            list.emplace(After{});
            seen = ids(*list);
        });
    }
    void more() {
        list->load_more();
        drain();
    }
};

} // namespace

TEST_F(Pages, LoadMoreAddsAPageUntilTheLastOne) {
    EXPECT_EQ(seen, "12+");
    list->load_more();
    list->load_more(); // nothing during a load
    EXPECT_TRUE(list->is_loading_more());
    drain();
    EXPECT_EQ(seen, "1234+");
    EXPECT_FALSE(list->is_loading_more());
    more();
    EXPECT_EQ(seen, "12345");
    more();
    EXPECT_EQ(calls, 3);
}

TEST_F(Pages, AFailedPageKeepsTheItems) {
    works = false;
    more();
    EXPECT_EQ(seen, "12+!");
    EXPECT_FALSE(list->failure());
    works = true;
    more();
    EXPECT_EQ(seen, "1234+");
}

TEST_F(Pages, AReloadReadsAllLoadedPagesAgain) {
    more();
    stored.insert(stored.begin(), Item{9});
    stored[3].text = "x"; // item 3
    client.invalidate({QueryKey::of<ListItems>()});
    drain();
    EXPECT_EQ(seen, "9123x+");
    EXPECT_EQ(calls, 4);
    stored.resize(1);
    list->reload();
    drain();
    EXPECT_EQ(seen, "9");
}

TEST_F(Pages, AnItemIsThereOnlyOneTime) {
    stored = {
        {1},
        {2},
        {1},
        {3},
    };
    list->load_more();
    stored = {
        {2},
        {2},
        {4},
    };
    drain();
    EXPECT_EQ(seen, "124+");
}

TEST_F(Pages, AReloadGivesUpTheNextPage) {
    list->load_more();
    list->reload();
    EXPECT_FALSE(list->is_loading_more());
    drain();
    EXPECT_EQ(seen, "12+");
    more();
    EXPECT_EQ(seen, "1234+");
}

TEST(PagedQuery, LoadsOnAnotherThreadAndStops) {
    auto const api = std::make_shared<Api>();
    std::optional<PagedQuery<ListItems>> list;
    State shown{true};
    App app(QueryClient{api}, [&] {
        if (*shown) {
            list.emplace(After{});
        }
    });
    ASSERT_TRUE(wait_for([&] {
        return ids(*list) == "12+";
    }));
    list->load_more();
    ASSERT_TRUE(wait_for([&] {
        return ids(*list) == "1234+";
    }));
    list->reload();
    ASSERT_TRUE(wait_for([&] {
        return !list->is_loading();
    }));
    EXPECT_EQ(ids(*list), "1234+");
    EXPECT_EQ(api->calls, 4);
    list->load_more();
    shown = false;
    drain();
    EXPECT_FALSE(list->is_loading_more());
    list.reset();
}

namespace {

/// Writes the text of an item, and shows it at once.
struct SetText {
    static std::vector<QueryKey> invalidates() {
        return {QueryKey::of<ListItems>(), QueryKey{"old"}};
    }
    static void optimistic(QueryPatch &patch,
                           Item const &input) {
        patch.update<ListItems>([=](std::vector<Item> &all) {
            for (Item &one : all) {
                if (one.id == input.id) {
                    one.text = input.text;
                }
            }
        });
        patch.update<Old>(input.id, [](int &value) {
            value = 100;
        });
    }
    static void run(
       Api &,
       Item const &,
       std::stop_token) {}
};

struct Optimistic : Pages {
    std::optional<Mutation<SetText>> set;
    std::string old_values;
    bool save_works = true;

    void SetUp() override {
        client.mock<Old>([](int input) {
            return input;
        });
        client.mock<SetText>([this](Item const &input) {
            if (!save_works && input.id == 1) {
                throw Error(5);
            }
            for (Item &one : stored) {
                if (one.id == input.id) {
                    one.text = input.text + "s"; // the server decides
                }
            }
        });
        Pages::SetUp();
        app.reset();
        app.emplace(client, [this] {
            list.emplace(After{});
            set.emplace();
            seen = ids(*list);
            old_values = std::to_string(*list_old(1)) + "," + std::to_string(*list_old(2));
        });
    }
    static std::shared_ptr<int const> list_old(int input) {
        static std::shared_ptr<int const> const none = std::make_shared<int const>(-1);
        auto const value = input == 1 ? Query<Old>{1}.value() : Query<Old>{2}.value();
        return value ? value : none;
    }
    std::string now() const {
        return ids(*list);
    }
};

} // namespace

TEST_F(Optimistic, ShowsTheChangeAtOnceAndThenTheRealValue) {
    EXPECT_EQ(seen + " " + old_values, "12+ 1,2");
    (*set)({1, "a"});
    EXPECT_EQ(now(), "1a2+"); // before the server knows it
    drain();
    EXPECT_EQ(seen, "1as2+");
    EXPECT_EQ(old_values, "1,2");
}

TEST_F(Optimistic, AnErrorBringsOnlyItsOwnValueBack) {
    save_works = false;
    (*set)(
       {1, "a"},
       {.on_error = [&] {
           EXPECT_EQ(now(), "12b+"); // the second one still runs
       }});
    (*set)({2, "b"});
    EXPECT_EQ(now(), "1a2b+");
    drain();
    EXPECT_EQ(seen, "12bs+");
}

TEST_F(Optimistic, AnOlderLoadDoesNotRemoveTheChange) {
    list->reload(); // reads the old text, and arrives during the save
    (*set)(
       {1, "a"},
       {.on_success = [&] {
           EXPECT_EQ(now(), "1a2+");
       }});
    list->reload();
    EXPECT_EQ(now(), "1a2+");
    drain();
    EXPECT_EQ(seen, "1as2+");
}

TEST_F(Optimistic, TheChangeStaysWhenTheReloadFails) {
    (*set)(
       {1, "a"},
       {.on_success = [&] {
           works = false;
       }});
    drain();
    EXPECT_TRUE(list->failure());
    EXPECT_EQ(now(), "1a2+");
    works = true;
    list->reload();
    drain();
    EXPECT_EQ(seen, "1as2+");
}

TEST_F(Optimistic, AnotherPageKeepsTheChange) {
    (*set)({3, "c"}); // an item of the next page
    list->load_more();
    (*set)({1, "a"});
    EXPECT_EQ(now(), "1a2+");
    drain();
    EXPECT_TRUE(seen.starts_with("1as2"));
    if (!seen.contains("3cs")) {
        more();
    }
    EXPECT_EQ(seen, "1as23cs4+");
}

namespace {

/// An earlier call takes longer.
struct Slow {
    static int run(Api &api,
                   int const &input,
                   std::stop_token) {
        std::this_thread::sleep_for(std::chrono::milliseconds(input));
        api.calls = input;
        return input;
    }
};

} // namespace

TEST(Mutation, TheCallsOfOneMethodKeepTheirOrder) {
    auto const api = std::make_shared<Api>();
    std::optional<Mutation<Slow>> slow;
    std::vector<int> ends;
    App app(QueryClient{api}, [&] {
        slow.emplace();
    });
    for (int const time : {30, 10, 1}) {
        (*slow)(
           time,
           {.on_success = [&](int input) {
               ends.push_back(input);
           }});
    }
    EXPECT_TRUE(wait_for([&] {
        return ends.size() == 3;
    }));
    EXPECT_EQ(ends, (std::vector<int>{30, 10, 1}));
    EXPECT_EQ(api->calls, 1);
    slow.reset();
}

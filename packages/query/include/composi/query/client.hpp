#pragma once

#include "composi/query/failure.hpp"
#include "composi/query/key.hpp"
#include "composi/query/method.hpp"

#include "composi/composition/component.hpp"
#include "composi/composition/local.hpp"
#include "composi/composition/node_builder.hpp"
#include "composi/reactive/drain.hpp"
#include "composi/reactive/scope.hpp"
#include "composi/reactive/state.hpp"

#include <chrono>
#include <concepts>
#include <cstddef>
#include <exception>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <stop_token>
#include <type_traits>
#include <typeindex>
#include <typeinfo>
#include <utility>
#include <vector>

namespace composi {
namespace detail {

class QueryCore;

/// One value of the cache, for one method and one input. Only the UI thread uses it.
class QueryEntry {
public:
    QueryEntry(std::type_index m, QueryKey k) : method(m), key(std::move(k)) {}
    virtual ~QueryEntry() = default;
    QueryEntry(QueryEntry const &) = delete;
    QueryEntry &operator=(QueryEntry const &) = delete;

    /// Counts the components that show the entry. A load that nobody needs stops, but not before the next drain,
    /// because another component can take over in the same one.
    void observe() { ++observers_; }
    void release();

    /// Starts a load, if none runs. The old value stays, and an old error goes away.
    void load(QueryCore &core);
    void load_if_stale(QueryCore &core) {
        if (!is_fresh()) {
            load(core);
        }
    }

    /// The same, and the load continues without a component.
    void preload(QueryCore &core) {
        load_if_stale(core);
        preloading_ = running_;
    }

    /// Makes the value old. Loads it again at once if a component shows it.
    void invalidate(QueryCore &core);

    /// Gives up the running load.
    void stop();

    bool is_fresh() const { return has_value() && !failure && !invalid_ && std::chrono::steady_clock::now() - loaded_at_ < stale_time(); }
    bool is_used() const { return observers_ > 0 || running_; }

    std::type_index const method;
    QueryKey const key;
    State<std::size_t> version{0}; // a new number for each new value or error
    State<bool> loading{false};
    std::optional<Failure> failure; // of the last load
    bool failure_logged = false;

protected:
    /// Brings the result back. Any thread can call it, one time.
    using Finish = std::function<void(std::shared_ptr<void const> value, std::exception_ptr error)>;

    virtual bool has_value() const = 0;
    virtual std::chrono::steady_clock::duration stale_time() const = 0;
    virtual void start(QueryCore &core, std::stop_token stop, Finish finish) = 0;
    /// Returns false if the value is equal to the old one.
    virtual bool take(std::shared_ptr<void const> value) = 0;

    std::weak_ptr<QueryEntry> self_; // QueryCore::entry() sets it
    friend class QueryCore;

private:
    void finish(QueryCore &core, std::shared_ptr<void const> value, std::exception_ptr const &error);
    void changed() { version = ++changes_; }

    std::size_t changes_ = 0;
    std::size_t observers_ = 0;
    std::size_t run_ = 0; // the number of the last load. The result of an older one has no effect
    bool running_ = false;
    bool preloading_ = false;
    bool invalid_ = false;
    std::stop_source stop_;
    std::chrono::steady_clock::time_point loaded_at_;
};

template <class M>
class MethodEntry;

/// The session, the cache, and the threads of a QueryClient.
class QueryCore : public std::enable_shared_from_this<QueryCore> {
public:
    QueryCore(std::shared_ptr<void> session, std::type_index type);
    ~QueryCore();
    QueryCore(QueryCore const &) = delete;
    QueryCore &operator=(QueryCore const &) = delete;

    /// Returns the entry of the method and the input, and makes it if there is none.
    template <class M>
    std::shared_ptr<MethodEntry<M>> entry(InputOf<M> const &input) {
        for (auto const &one : entries_) {
            if (one->method == typeid(M)) {
                if (auto found = std::static_pointer_cast<MethodEntry<M>>(one); found->input == input) {
                    return found;
                }
            }
        }
        CurrentScope const none(nullptr); // the State belongs to the cache, and not to the component that asks first
        auto made = std::make_shared<MethodEntry<M>>(input);
        made->self_ = made;
        add(made);
        return made;
    }

    template <class S>
    std::shared_ptr<S> session() const {
        check_session(typeid(S));
        return std::static_pointer_cast<S>(session_);
    }

    template <class M>
    std::function<OutputOf<M>(InputOf<M> const &)> mock() const {
        auto const found = mocks_.find(typeid(M));
        return found == mocks_.end() ? nullptr : *std::static_pointer_cast<std::function<OutputOf<M>(InputOf<M> const &)> const>(found->second);
    }
    void set_mock(std::type_index method, std::shared_ptr<void const> function) { mocks_[method] = std::move(function); }

    void invalidate(std::vector<QueryKey> const &keys);

    /// Runs `task` on another thread.
    void run(std::function<void()> task);

private:
    class Workers;

    void add(std::shared_ptr<QueryEntry> entry);
    void check_session(std::type_index type) const;

    std::shared_ptr<void> session_;
    std::type_index session_type_;
    std::vector<std::shared_ptr<QueryEntry>> entries_; // the newest one is last
    std::map<std::type_index, std::shared_ptr<void const>> mocks_;
    std::unique_ptr<Workers> workers_;
};

template <class M>
class MethodEntry : public QueryEntry {
public:
    using Output = OutputOf<M>;

    explicit MethodEntry(InputOf<M> i) : QueryEntry(typeid(M), key_of<M>(i)), input(std::move(i)) {}

    InputOf<M> const input;
    std::shared_ptr<Output const> value;

protected:
    bool has_value() const override { return value != nullptr; }
    std::chrono::steady_clock::duration stale_time() const override { return stale_time_of<M>(); }

    void start(QueryCore &core, std::stop_token stop, Finish finish) override {
        auto const work = [finish](auto const &call) {
            std::shared_ptr<Output const> result;
            std::exception_ptr error;
            try {
                result = std::make_shared<Output const>(call());
            } catch (...) {
                error = std::current_exception();
            }
            finish(std::move(result), error);
        };
        if (auto const mock = core.template mock<M>()) {
            post([=, input = input] { work([&] { return mock(input); }); }); // on the UI thread, so a test does not wait
            return;
        }
        core.run([=, input = input, session = core.template session<typename Traits<M>::Session>()] {
            if (!stop.stop_requested()) {
                work([&] { return run_method<M>(*session, input, stop); });
            }
        });
    }

    bool take(std::shared_ptr<void const> next) override {
        auto typed = std::static_pointer_cast<Output const>(std::move(next));
        if constexpr (std::equality_comparable<Output>) {
            if (value && *value == *typed) {
                return false;
            }
        }
        value = std::move(typed);
        return true;
    }
};

} // namespace detail

/// Runs the methods, and keeps their values in memory. An app has one for each session, for example for each user:
///   QueryClient const client{std::make_shared<Api>(token)};
///   ProvideQueries(client, [=] { ... });
/// A copy shares the same client. The end of the last copy waits for the requests that still run.
/// Only the UI thread can use it.
class QueryClient {
public:
    /// `session` is the first parameter of `run` in each method.
    template <class Session>
    explicit QueryClient(std::shared_ptr<Session> session) : core_(std::make_shared<detail::QueryCore>(std::move(session), typeid(Session))) {}

    /// A client that only has mocks.
    QueryClient() : core_(std::make_shared<detail::QueryCore>(nullptr, typeid(void))) {}

    /// Loads a value before a component needs it. It does nothing if the cache has a fresh one.
    template <QueryMethod M>
    void preload(std::type_identity_t<InputOf<M>> const &input = {}) const {
        core_->template entry<M>(input)->preload(*core_);
    }

    /// Makes each value old whose key starts with one of `keys`. The ones that a component shows load again at once.
    void invalidate(std::vector<QueryKey> const &keys) const { core_->invalidate(keys); }

    /// Replaces the request of a method, for a test or a preview: `client.mock<GetProfile>([](int id) { return Profile{id}; })`.
    /// The function runs on the UI thread in the next drain, and it can throw.
    template <QueryMethod M, class F>
    void mock(F function) const {
        using Function = std::function<OutputOf<M>(InputOf<M> const &)>;
        if constexpr (std::invocable<F const &>) {
            core_->set_mock(typeid(M), std::make_shared<Function const>([=](InputOf<M> const &) { return function(); }));
        } else {
            core_->set_mock(typeid(M), std::make_shared<Function const>(std::move(function)));
        }
    }

    bool operator==(QueryClient const &) const = default;

private:
    template <QueryMethod M>
    friend class Query;
    std::shared_ptr<detail::QueryCore> core_;
};

/// Gives `client` to each Query inside `content`. Another client starts all of them again, for example after a sign-in.
void ProvideQueries(QueryClient client, NodeBuilder content);

namespace detail {

/// The client of the nearest ProvideQueries(). Throws std::logic_error without one.
QueryClient const &current_query_client();

} // namespace detail
} // namespace composi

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
#include <unordered_set>
#include <utility>
#include <vector>

namespace composi {
namespace detail {

class QueryCore;

/// Brings the result of a request back. Any thread can call it, one time.
using Finish = std::function<void(std::shared_ptr<void const> value, std::exception_ptr error)>;

/// One value of the cache, for one method and one input. Only the UI thread uses it.
class QueryEntry {
public:
    QueryEntry(std::type_index t,
               QueryKey k)
        : type(t),
          key(std::move(k)) {}
    virtual ~QueryEntry() = default;
    QueryEntry(QueryEntry const &) = delete;
    QueryEntry &operator=(QueryEntry const &) = delete;

    /// Counts the components that show the entry. A load that nobody needs stops, but not before the next drain,
    /// because another component can take over in the same one.
    void observe() {
        ++observers_;
    }
    void release();

    /// Starts a load, if none runs. The old value stays, and an old error goes away.
    void load(QueryCore &core);
    void load_if_stale(QueryCore &core) {
        if (!is_fresh()) {
            load(core);
        }
    }

    /// The same, and the load continues without a component. It does nothing if a component shows the entry.
    void preload(QueryCore &core) {
        if (observers_ == 0) {
            load_if_stale(core);
            preloading_ = running_;
        }
    }

    /// Makes the value old. Loads it again at once if a component shows it.
    void invalidate(QueryCore &core);

    /// Gives up the running load.
    void stop();

    /// Changes the visible value for a mutation. The value of the server stays below, so an error only removes the change.
    void patch(std::size_t mutation,
               std::function<void(void *)> change);

    /// The end of the mutation. After a success, the change stays until a load that starts now or later brings the real value.
    void end_patch(std::size_t mutation,
                   bool succeeded);

    bool is_fresh() const {
        return has_value() && !failure && !invalid_ && std::chrono::steady_clock::now() - loaded_at_ < stale_time();
    }
    bool is_used() const {
        return observers_ > 0 || running_;
    }

    std::type_index const type;
    QueryKey const key;
    State<std::size_t> version{0}; // a new number for each new value or error
    State<bool> loading{false};
    std::optional<Failure> failure; // of the last load
    bool failure_logged = false;

protected:
    virtual bool has_value() const = 0;
    virtual std::chrono::steady_clock::duration stale_time() const = 0;
    virtual void start(QueryCore &core,
                       std::stop_token stop,
                       Finish finish) = 0;
    /// Stores the value of the server.
    virtual void take(std::shared_ptr<void const> value) = 0;
    /// Makes the visible value again, from the one of the server and the patches.
    virtual void refresh() = 0;
    /// Gives up the request for one more page, because its place in the list is old, or because nobody needs it.
    virtual void stop_more() {}
    bool is_running() const {
        return running_;
    }
    void changed() {
        version = ++changes_;
    }
    bool has_patches() const {
        return !patches_.empty();
    }
    void apply_patches(void *value) const {
        for (Patch const &one : patches_) {
            one.change(value);
        }
    }

    std::weak_ptr<QueryEntry> self_; // QueryCore::entry() sets it
    friend class QueryCore;

private:
    struct Patch {
        std::size_t mutation;
        std::function<void(void *)> change;
        std::optional<std::size_t> ended_in = {}; // the number of the last load at the end of the mutation
    };

    void finish(QueryCore &core,
                std::shared_ptr<void const> value,
                std::exception_ptr const &error);

    std::size_t changes_ = 0;
    std::size_t observers_ = 0;
    std::size_t run_ = 0; // the number of the last load. The result of an older one has no effect
    bool running_ = false;
    bool preloading_ = false;
    bool invalid_ = false;
    std::vector<Patch> patches_; // the oldest one is first
    std::stop_source stop_;
    std::chrono::steady_clock::time_point loaded_at_;
};

template <class Entry>
class Reader;

/// The session, the cache, and the threads of a QueryClient.
class QueryCore : public std::enable_shared_from_this<QueryCore> {
public:
    QueryCore(std::shared_ptr<void> session,
              std::type_index type);
    ~QueryCore();
    QueryCore(QueryCore const &) = delete;
    QueryCore &operator=(QueryCore const &) = delete;

    /// Returns the entry of the type and the input, and makes it if there is none.
    template <class Entry>
    std::shared_ptr<Entry> entry(typename Entry::Input const &input) {
        for (auto const &one : entries_) {
            if (one->type == typeid(Entry)) {
                if (auto found = std::static_pointer_cast<Entry>(one); found->input == input) {
                    return found;
                }
            }
        }
        CurrentScope const none(nullptr); // the State belongs to the cache, and not to the component that asks first
        auto made = std::make_shared<Entry>(input);
        made->self_ = made;
        add(made);
        return made;
    }

    template <class Entry, class F>
    void for_each(F const &body) const {
        for (auto const &one : entries_) {
            if (one->type == typeid(Entry)) {
                body(static_cast<Entry &>(*one));
            }
        }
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
    void set_mock(std::type_index method,
                  std::shared_ptr<void const> function) {
        mocks_[method] = std::move(function);
    }

    void invalidate(std::vector<QueryKey> const &keys);

    /// Runs `body` on another thread. It gets a function that runs the method with an input, one or more times.
    /// With a mock, it runs on the UI thread in the next drain, so a test does not wait.
    /// With `in_order`, the requests of one method run one after the other.
    template <class M, class Body>
    void request(Body body,
                 std::stop_token stop,
                 Finish finish,
                 bool in_order = false) {
        auto const work = [body = std::move(body), finish = std::move(finish)](auto const &method) {
            std::shared_ptr<void const> result;
            std::exception_ptr error;
            try {
                using Result = decltype(body(method));
                if constexpr (std::is_void_v<Result>) {
                    body(method);
                } else {
                    result = std::make_shared<Result const>(body(method));
                }
            } catch (...) {
                error = std::current_exception();
            }
            finish(std::move(result), error);
        };
        if (auto const function = mock<M>()) {
            post([=] {
                work(function);
            });
            return;
        }
        auto task = [=, session = session<typename Traits<M>::Session>()] {
            if (!stop.stop_requested()) {
                work([&](InputOf<M> const &input) {
                    return run_method<M>(
                       *session,
                       input,
                       stop);
                });
            }
        };
        if (in_order) {
            run_in_order(typeid(M), std::move(task));
        } else {
            run(std::move(task));
        }
    }

    /// The end of a mutation, on the UI thread.
    using MutationEnd = std::function<void(QueryCore &core, std::shared_ptr<void const> const &value, std::exception_ptr const &error)>;

    /// Runs the method for a Mutation, and returns the number of the mutation. Nothing stops it.
    /// The calls of one method keep their order, so the last one wins on the server too.
    /// `end` stays here and not on the worker thread, because it holds a State.
    template <class M>
    std::size_t mutate(InputOf<M> const &input,
                       MutationEnd end) {
        std::size_t const id = ++last_mutation_;
        request<M>(
           [=](auto const &method) {
               return method(input);
           },
           {},
           [weak = weak_from_this(), id](std::shared_ptr<void const> value,
                                         std::exception_ptr error) {
               post([=] {
                   if (auto const core = weak.lock()) {
                       core->end_mutation(
                          id,
                          value,
                          error);
                   }
               });
           },
           true);
        mutations_.emplace(id, std::move(end));
        return id;
    }

private:
    class Workers;
    struct Lane;

    void add(std::shared_ptr<QueryEntry> entry);
    void check_session(std::type_index type) const;
    void end_mutation(std::size_t id,
                      std::shared_ptr<void const> const &value,
                      std::exception_ptr const &error);
    void run(std::function<void()> task);
    void run_in_order(std::type_index method,
                      std::function<void()> task);

    std::shared_ptr<void> session_;
    std::type_index session_type_;
    std::vector<std::shared_ptr<QueryEntry>> entries_; // the newest one is last
    std::map<std::type_index, std::shared_ptr<void const>> mocks_;
    std::map<std::size_t, MutationEnd> mutations_; // the ones that run
    std::size_t last_mutation_ = 0;
    std::map<std::type_index, std::shared_ptr<Lane>> lanes_; // one for each method of a mutation
    std::unique_ptr<Workers> workers_;
};

/// An entry with a value of the type `Stored`.
template <class Stored>
class ValueEntry : public QueryEntry {
public:
    using QueryEntry::QueryEntry;

    std::shared_ptr<Stored const> value; // the visible one

protected:
    /// The part of the value that a patch changes.
    virtual void *patched_part(Stored &all) const = 0;

    bool has_value() const override {
        return server_value_ != nullptr;
    }
    void take(std::shared_ptr<void const> next) override {
        server_value_ = std::static_pointer_cast<Stored const>(std::move(next));
        refresh();
    }
    void refresh() override {
        if (!server_value_) {
            return;
        }
        std::shared_ptr<Stored const> next = server_value_;
        if (has_patches()) {
            auto copy = std::make_shared<Stored>(*server_value_);
            apply_patches(patched_part(*copy));
            next = std::move(copy);
        }
        if constexpr (std::equality_comparable<Stored>) {
            if (value && *value == *next) {
                return; // the readers do not run
            }
        }
        value = std::move(next);
        changed();
    }

    std::shared_ptr<Stored const> server_value_; // without the patches
};

template <class M>
class MethodEntry : public ValueEntry<OutputOf<M>> {
public:
    using Input = InputOf<M>;
    using Shown = OutputOf<M>;

    explicit MethodEntry(InputOf<M> i)
        : ValueEntry<Shown>(
             typeid(MethodEntry),
             key_of<M>(i)),
          input(std::move(i)) {}

    Input const input;

    std::shared_ptr<Shown const> shown() const {
        return this->value;
    }

protected:
    void *patched_part(Shown &all) const override {
        return &all;
    }
    std::chrono::steady_clock::duration stale_time() const override {
        return stale_time_of<M>();
    }

    void start(QueryCore &core,
               std::stop_token stop,
               Finish finish) override {
        core.template request<M>(
           [input = input](auto const &method) {
               return method(input);
           },
           std::move(stop),
           std::move(finish));
    }
};

/// The loaded pages of a list, as one value.
template <class M>
struct Pages {
    std::vector<ItemOf<M>> items;
    std::optional<InputOf<M>> next; // nothing after the last page
    std::size_t count = 0;

    void add(InputOf<M> const &input,
             OutputOf<M> const &page) {
        std::unordered_set<std::remove_cvref_t<decltype(items.front().id)>> seen;
        for (auto const &item : items) {
            seen.insert(item.id);
        }
        for (auto const &item : items_of(page)) { // a new item on the server moves an old one to the next page
            if (seen.insert(item.id).second) {
                items.push_back(item);
            }
        }
        next = M::next(input, page);
        ++count;
    }
    bool operator==(Pages const &) const
        requires std::equality_comparable<ItemOf<M>>
    = default;
};

/// The pages of a PagedQuery. A load reads all pages again that the list has, one after the other, so the user keeps the place.
template <class M>
class PagedEntry : public ValueEntry<Pages<M>> {
public:
    using Input = InputOf<M>;
    using Shown = std::vector<ItemOf<M>>;

    explicit PagedEntry(Input i)
        : ValueEntry<Pages<M>>(
             typeid(PagedEntry),
             key_of<M>(i)),
          input(std::move(i)) {}

    Input const input;
    State<bool> loading_more{false};
    State<std::optional<Failure>> more_failure{std::nullopt};

    std::shared_ptr<Shown const> shown() const {
        return this->value ? std::shared_ptr<Shown const>(this->value, &this->value->items) : nullptr;
    }

    void load_more(QueryCore &core) {
        CurrentScope const none(nullptr);
        if (this->is_running() || more_running_ || !this->server_value_ || !this->server_value_->next) {
            return;
        }
        more_running_ = true;
        loading_more = true;
        more_failure = std::nullopt;
        more_stop_ = std::stop_source{};
        core.template request<M>(
           [next = *this->server_value_->next](auto const &method) {
               return method(next);
           },
           more_stop_.get_token(),
           [weak = this->self_, run = ++more_run_](std::shared_ptr<void const> page,
                                                   std::exception_ptr error) {
               post([=] {
                   if (auto const entry = std::static_pointer_cast<PagedEntry>(weak.lock()); entry && entry->more_running_ && entry->more_run_ == run) {
                       entry->finish_more(std::static_pointer_cast<OutputOf<M> const>(page), error);
                   }
               });
           });
    }

protected:
    void *patched_part(Pages<M> &all) const override {
        return &all.items;
    }
    std::chrono::steady_clock::duration stale_time() const override {
        return stale_time_of<M>();
    }

    void start(QueryCore &core,
               std::stop_token stop,
               Finish finish) override {
        auto const read = [input = input, count = this->server_value_ ? this->server_value_->count : 1, stop](auto const &method) {
            Pages<M> all;
            all.next = input;
            while (all.next && all.count < count && !stop.stop_requested()) {
                Input const now = *all.next;
                all.add(now, method(now));
            }
            return all;
        };
        core.template request<M>(
           read,
           stop,
           std::move(finish));
    }

    void stop_more() override {
        more_stop_.request_stop();
        more_running_ = false;
        loading_more = false;
        more_failure = std::nullopt;
    }

private:
    void finish_more(std::shared_ptr<OutputOf<M> const> const &page,
                     std::exception_ptr const &error) {
        more_running_ = false;
        loading_more = false;
        if (error) {
            more_failure = Failure{error};
            return;
        }
        auto all = std::make_shared<Pages<M>>(*this->server_value_);
        all->add(*this->server_value_->next, *page);
        this->take(std::move(all));
    }

    bool more_running_ = false;
    std::size_t more_run_ = 0;
    std::stop_source more_stop_;
};

template <class M>
struct EntryType {
    using type = MethodEntry<M>;
};
template <PagedMethod M>
struct EntryType<M> {
    using type = PagedEntry<M>;
};

/// The type of the value that a component sees.
template <class M>
using ShownBy = typename EntryType<M>::type::Shown;

template <class M>
void preload(QueryCore &core,
             InputOf<M> const &input) {
    core.template entry<typename EntryType<M>::type>(input)->preload(core);
}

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
    explicit QueryClient(std::shared_ptr<Session> session)
        : core_(std::make_shared<detail::QueryCore>(std::move(session), typeid(Session))) {}

    /// A client that only has mocks.
    QueryClient()
        : core_(std::make_shared<detail::QueryCore>(nullptr, typeid(void))) {}

    /// The same as a Preload, for code that is not in a component.
    template <QueryMethod M>
    void preload(std::type_identity_t<InputOf<M>> const &input = {}) const {
        detail::preload<M>(*core_, input);
    }

    /// Makes each value old whose key starts with one of `keys`. The ones that a component shows load again at once.
    void invalidate(std::vector<QueryKey> const &keys) const {
        core_->invalidate(keys);
    }

    /// Replaces the request of a method, for a test or a preview: `client.mock<GetProfile>([](int id) { return Profile{id}; })`.
    /// The function runs on the UI thread in the next drain, and it can throw.
    template <QueryMethod M, class F>
    void mock(F function) const {
        using Function = std::function<OutputOf<M>(InputOf<M> const &)>;
        if constexpr (std::invocable<F const &>) {
            core_->set_mock(typeid(M), std::make_shared<Function const>([=](InputOf<M> const &) {
                                return function();
                            }));
        } else {
            core_->set_mock(typeid(M), std::make_shared<Function const>(std::move(function)));
        }
    }

    bool operator==(QueryClient const &) const = default;

private:
    template <class Entry>
    friend class detail::Reader;
    template <QueryMethod M>
    friend class Mutation;
    template <QueryMethod M>
    friend class Preload;
    std::shared_ptr<detail::QueryCore> core_;
};

/// Gives `client` to each Query and Mutation inside `content`. Another client starts each Query again, for example after a sign-in.
void ProvideQueries(QueryClient client,
                    NodeBuilder content);

namespace detail {

/// The client of the nearest ProvideQueries(). Throws std::logic_error without one.
QueryClient const &current_query_client();

} // namespace detail
} // namespace composi

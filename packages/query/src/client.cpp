#include "composi/query/client.hpp"

#include "composi/query/mutation.hpp"
#include "composi/query/paged_query.hpp"
#include "composi/query/preload.hpp"
#include "composi/query/query.hpp"

#include <algorithm>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>

namespace composi {
namespace detail {
namespace {

constexpr std::size_t kMaxThreads = 8;

/// The cache keeps this number of entries, and more only if components show them.
constexpr std::size_t kMaxEntries = 200;

Local<std::optional<QueryClient>> const query_client{std::nullopt};

} // namespace

void QueryEntry::release() {
    --observers_;
    if (observers_ == 0 && !preloading_) {
        post([weak = self_] {
            if (auto const entry = weak.lock(); entry && entry->observers_ == 0 && !entry->preloading_) {
                entry->stop();
            }
        });
    }
}

void QueryEntry::load(QueryCore &core) {
    if (running_) {
        return;
    }
    CurrentScope const none(nullptr); // a component can start a load, but must not subscribe to it
    running_ = true;
    invalid_ = false;
    loading = true;
    if (failure) {
        failure.reset();
        changed();
    }
    stop_more();
    stop_ = std::stop_source{};
    // A worker holds only weak pointers, because a State must not die on another thread.
    start(
       core,
       stop_.get_token(),
       [weak = self_, weak_core = core.weak_from_this(), run = ++run_](std::shared_ptr<void const> value,
                                                                       std::exception_ptr error) {
           post([=] {
               auto const entry = weak.lock();
               auto const alive = weak_core.lock();
               if (entry && alive && entry->running_ && entry->run_ == run) {
                   entry->finish(
                      *alive,
                      value,
                      error);
               }
           });
       });
}

void QueryEntry::finish(QueryCore &core,
                        std::shared_ptr<void const> value,
                        std::exception_ptr const &error) {
    running_ = false;
    preloading_ = false;
    loading = false;
    if (error) {
        failure = Failure{error};
        failure_logged = false;
        changed();
    } else {
        loaded_at_ = std::chrono::steady_clock::now();
        std::erase_if(patches_, [this](Patch const &one) {
            return one.ended_in && run_ > *one.ended_in;
        });
        take(std::move(value));
        save(core);
    }
    if (invalid_ && observers_ > 0) {
        load(core); // the data changed while the request ran
    }
}

void QueryEntry::invalidate(QueryCore &core) {
    invalid_ = true;
    if (observers_ > 0) {
        load(core);
    }
}

void QueryEntry::stop() {
    stop_more();
    if (running_) {
        stop_.request_stop();
        running_ = false;
        preloading_ = false;
        loading = false;
    }
}

void QueryEntry::patch(std::size_t mutation,
                       std::function<void(void *)> change) {
    CurrentScope const none(nullptr);
    patches_.push_back({mutation, std::move(change)});
    refresh();
}

void QueryEntry::end_patch(std::size_t mutation,
                           bool succeeded) {
    if (succeeded) {
        for (Patch &one : patches_) {
            if (one.mutation == mutation) {
                one.ended_in = run_; // a load that runs now can have the old value
            }
        }
    } else if (std::erase_if(patches_, [=](Patch const &one) {
                   return one.mutation == mutation;
               })
               > 0) {
        refresh();
    }
}

/// Threads that start when there is work for them.
class QueryCore::Workers {
public:
    /// Waits for the tasks that still run.
    ~Workers() {
        {
            std::lock_guard const lock(mutex_);
            done_ = true;
        }
        wake_.notify_all();
        for (std::thread &thread : threads_) {
            thread.join();
        }
    }

    void run(std::function<void()> task) {
        std::lock_guard const lock(mutex_);
        tasks_.push_back(std::move(task));
        if (tasks_.size() > idle_ && threads_.size() < kMaxThreads) {
            threads_.emplace_back([this] {
                work();
            });
        } else {
            wake_.notify_one();
        }
    }

private:
    void work() {
        std::unique_lock lock(mutex_);
        for (;;) {
            ++idle_;
            wake_.wait(lock, [this] {
                return done_ || !tasks_.empty();
            });
            --idle_;
            if (tasks_.empty()) {
                return;
            }
            std::function<void()> task = std::move(tasks_.front());
            tasks_.pop_front();
            lock.unlock();
            task();
            task = nullptr; // its captures must not wait for the next task
            lock.lock();
        }
    }

    std::mutex mutex_;
    std::condition_variable wake_;
    std::deque<std::function<void()>> tasks_;
    std::vector<std::thread> threads_;
    std::size_t idle_ = 0;
    bool done_ = false;
};

QueryCore::QueryCore(std::shared_ptr<void> session,
                     std::type_index type,
                     QueryClientOptions options)
    : session_(std::move(session)),
      session_type_(type),
      files_(options.folder.empty() ? nullptr : std::make_shared<QueryFiles>(std::move(options))),
      workers_(std::make_unique<Workers>()) {
    if (files_) {
        run([files = files_] {
            files->remove_oldest();
        });
    }
}

QueryCore::~QueryCore() {
    for (auto const &entry : entries_) {
        entry->stop();
    }
    workers_.reset();
}

void QueryCore::run(std::function<void()> task) {
    workers_->run(std::move(task));
}

void QueryCore::end_mutation(std::size_t id,
                             std::shared_ptr<void const> const &value,
                             std::exception_ptr const &error) {
    for (auto const &entry : entries_) {
        entry->end_patch(id, error == nullptr);
    }
    auto const end = mutations_.extract(id);
    end.mapped()(
       *this,
       value,
       error);
}

/// The tasks that wait for the one before.
struct QueryCore::Lane {
    std::mutex mutex;
    std::deque<std::function<void()>> tasks;
    bool runs = false;
};

void QueryCore::run_in_order(std::type_index method,
                             std::function<void()> task) {
    auto &lane = lanes_[method];
    if (!lane) {
        lane = std::make_shared<Lane>();
    }
    {
        std::lock_guard const lock(lane->mutex);
        lane->tasks.push_back(std::move(task));
        if (std::exchange(lane->runs, true)) {
            return; // the thread of the lane takes it
        }
    }
    run([lane] {
        for (;;) {
            std::function<void()> next;
            {
                std::lock_guard const lock(lane->mutex);
                if (lane->tasks.empty()) {
                    lane->runs = false;
                    return;
                }
                next = std::move(lane->tasks.front());
                lane->tasks.pop_front();
            }
            next();
        }
    });
}

void QueryCore::add(std::shared_ptr<QueryEntry> entry) {
    if (entries_.size() >= kMaxEntries) {
        auto const oldest = std::ranges::find_if(entries_, [](auto const &one) {
            return !one->is_used();
        });
        if (oldest != entries_.end()) {
            entries_.erase(oldest);
        }
    }
    entries_.push_back(std::move(entry));
}

void QueryCore::check_session(std::type_index type) const {
    if (session_type_ != type) {
        throw std::logic_error("composi: the session of the QueryClient does not have the type that the method needs, and the method has no mock");
    }
}

void QueryCore::invalidate(std::vector<QueryKey> const &keys) {
    auto const all = entries_; // a load can add one
    for (auto const &entry : all) {
        if (std::ranges::any_of(keys, [&](QueryKey const &key) {
                return entry->key.starts_with(key);
            })) {
            entry->invalidate(*this);
        }
    }
}

void QueryCore::clear() {
    if (files_) {
        std::exchange(files_, nullptr)->close();
    }
    std::erase_if(entries_, [](auto const &entry) {
        if (entry->observers_ > 0) {
            return false;
        }
        entry->stop();
        return true;
    });
}

void QueryCore::log_save_failure(Failure const &failure) {
    std::fprintf(
       stderr,
       "composi: `save` of a method failed: %s\n",
       failure.message().c_str());
}

QueryClient const &current_query_client() {
    std::optional<QueryClient> const &client = query_client.current();
    if (!client) {
        throw std::logic_error("composi: a Query, a Mutation, or a Preload needs a ProvideQueries() around it");
    }
    return *client;
}

void check_new_case(bool is_new) {
    if (!is_new) {
        throw std::logic_error("composi: match() has the same case two times");
    }
}

void log_failure(QueryEntry &entry) {
    if (!std::exchange(entry.failure_logged, true)) {
        std::fprintf(
           stderr,
           "composi: a query failed, and its match() has no when::failure: %s\n",
           entry.failure->message().c_str());
    }
}

std::shared_ptr<MutationState> make_mutation_state() {
    CurrentScope const none(nullptr);
    return std::make_shared<MutationState>();
}

void throw_no_client() {
    throw std::logic_error("composi: the QueryClient of the Mutation does not exist any more");
}

void log_failure(Failure const &failure) {
    std::fprintf(
       stderr,
       "composi: a mutation failed, and the call has no on_error: %s\n",
       failure.message().c_str());
}

} // namespace detail

void ProvideQueries(QueryClient client,
                    NodeBuilder content) {
    ProvideLocal(
       detail::query_client,
       std::move(client),
       std::move(content));
}

} // namespace composi

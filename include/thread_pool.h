#ifndef GUARD_THREAD_POOL_H
#define GUARD_THREAD_POOL_H
#include "function_wrapper.h"
#include "join_threads.h"
#include "lock_free_queue.h"
#include "work_stealing_queue.h"
#include <atomic>
#include <cstddef>
#include <deque>
#include <functional>
#include <future>
#include <iterator>
#include <memory>
#include <mutex>
#include <queue>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

class thread_pool {
    using task_type = function_wrapper;

public:
    thread_pool();
    template <class Func>
    std::future<std::invoke_result_t<Func>> submit(Func f);
    void run_pending_task();
    ~thread_pool();

private:
    std::atomic<bool> done;
    lock_free_queue<task_type> pool_task_queue;
    std::vector<std::unique_ptr<work_stealing_queue>> local_task_queues;
    inline static thread_local work_stealing_queue* my_local_task_queue;
    inline static thread_local std::size_t my_thread_id;
    std::vector<std::thread> threads;
    join_threads joiner;

    void worker_thread(std::size_t thread_id);
    bool try_pop_local_queue(task_type& task);
    bool try_pop_pool_queue(task_type& task);
    bool try_steal_task(task_type& task);
};

inline void thread_pool::worker_thread(std::size_t thread_id) {
    my_local_task_queue = local_task_queues[thread_id].get();
    my_thread_id = thread_id;
    while (!done.load()) {
        run_pending_task();
    }
}

inline bool thread_pool::try_pop_local_queue(task_type& task) {
    return my_local_task_queue && my_local_task_queue->try_pop(task);
}

inline bool thread_pool::try_pop_pool_queue(task_type& task) {
    return pool_task_queue.pop(task);
}

inline bool thread_pool::try_steal_task(task_type& task) {
    if (!my_local_task_queue) {
        return false;
    }
    for (int i = 0; i != threads.size() - 1; i++) {
        std::size_t other_thread_id = (i + my_thread_id) % threads.size();
        if (local_task_queues[other_thread_id]->try_pop(task)) {
            return true;
        }
    }
    return false;
}

inline thread_pool::thread_pool() : joiner(threads), done(false) {
    try {
        const std::size_t hardware_threads =
            std::thread::hardware_concurrency();
        const std::size_t num_threads =
            (hardware_threads != 0) ? hardware_threads : 2;
        threads.reserve(num_threads);
        for (int i = 0; i != num_threads; i++) {
            local_task_queues.emplace_back(
                std::make_unique<work_stealing_queue>());
            threads.emplace_back(&thread_pool::worker_thread, this, i);
        }
    } catch (...) {
        done.store(true);
        throw;
    }
}

template <class Func>
std::future<std::invoke_result_t<Func>> thread_pool::submit(Func f) {
    using return_type = std::invoke_result_t<Func>;
    std::packaged_task<return_type()> task(f);
    std::future<return_type> res = task.get_future();
    if (my_local_task_queue) {
        my_local_task_queue->push(std::move(task));
    } else {
        pool_task_queue.push(std::move(task));
    }
    return res;
}

inline void thread_pool::run_pending_task() {
    task_type task;
    if (try_pop_local_queue(task) || try_pop_pool_queue(task) ||
        try_steal_task(task)) {
        task();
    } else {
        std::this_thread::yield();
    }
}

inline thread_pool::~thread_pool() { done.store(true); }
#endif // !GUARD_THREAD_POOL_H

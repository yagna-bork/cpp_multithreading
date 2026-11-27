#ifndef GUARD_WORK_STEALING_QUEUE_H
#define GUARD_WORK_STEALING_QUEUE_H
#include "function_wrapper.h"
#include <deque>
#include <mutex>

class work_stealing_queue {
    using task_type = function_wrapper;

public:
    void push(task_type&& task);
    bool try_pop(task_type& task);
    bool try_steal(task_type& task);
    bool empty() const;

private:
    std::deque<task_type> the_queue;
    mutable std::mutex the_mutex;
};

inline void work_stealing_queue::push(task_type&& task) {
    std::lock_guard lk(the_mutex);
    the_queue.push_front(std::move(task));
}

inline bool work_stealing_queue::try_pop(task_type& task) {
    std::lock_guard lk(the_mutex);
    if (the_queue.empty()) {
        return false;
    }
    task = std::move(the_queue.front());
    the_queue.pop_front();
    return true;
}

inline bool work_stealing_queue::try_steal(task_type& task) {
    std::lock_guard lk(the_mutex);
    if (the_queue.empty()) {
        return false;
    }
    task = std::move(the_queue.back());
    the_queue.pop_back();
    return true;
}

inline bool work_stealing_queue::empty() const {
    std::lock_guard lk(the_mutex);
    return the_queue.empty();
}
#endif // !GUARD_WORK_STEALING_QUEUE_H

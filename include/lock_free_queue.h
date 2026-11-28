#ifndef GUARD_LOCK_FREE_QUEUE_H
#define GUARD_LOCK_FREE_QUEUE_H
#include <algorithm>
#include <atomic>
#include <iostream>
#include <memory>
#include <utility>

template <class T> class lock_free_queue {
public:
    lock_free_queue() : head(new node), tail(head.load().ptr) {}
    lock_free_queue(const lock_free_queue&) = delete;
    lock_free_queue& operator=(const lock_free_queue&) = delete;

    void push(const T& data);
    void push(T&& data);
    std::unique_ptr<T> pop();
    bool pop(T& value);

private:
    struct node;
    struct counted_node_ptr {
        node* ptr;
        // https://stackoverflow.com/questions/35534305/compare-exchange-strong-
        // failing-despite-data-matching-expected-value
        unsigned long long external_count;
        counted_node_ptr() : ptr(nullptr), external_count(0) {}
        counted_node_ptr(node* ptr) : ptr(ptr), external_count(1) {}

        void free_reference();
        void free_external_count();
    };

    struct node_counts {
        int internal_count : 30;
        unsigned external_ptrs : 2;
        node_counts() : internal_count(0), external_ptrs(2) {}
    };

    struct node {
        std::atomic<T*> data;
        std::atomic<counted_node_ptr> next;
        std::atomic<node_counts> counts;
    };

    std::atomic<counted_node_ptr> head;
    std::atomic<counted_node_ptr> tail;

    static void
    increase_external_count(std::atomic<counted_node_ptr>& old_count,
                            counted_node_ptr& new_count);

    void set_new_tail(counted_node_ptr& old_tail, counted_node_ptr& new_tail);
    void do_push(std::unique_ptr<T> new_data);
};

template <class T>
void lock_free_queue<T>::increase_external_count(
    std::atomic<counted_node_ptr>& count, counted_node_ptr& old_count) {
    counted_node_ptr new_count;
    do {
        new_count = old_count;
        ++new_count.external_count;
    } while (!count.compare_exchange_strong(old_count, new_count));
    old_count.external_count = new_count.external_count;
}

template <class T> void lock_free_queue<T>::counted_node_ptr::free_reference() {
    node_counts old_counts = ptr->counts.load();
    node_counts new_counts;
    do {
        new_counts = old_counts;
        --new_counts.internal_count;
    } while (ptr->counts.compare_exchange_strong(old_counts, new_counts));

    if (!new_counts.internal_count && !new_counts.external_ptrs)
        delete ptr;
}

template <class T>
void lock_free_queue<T>::counted_node_ptr::free_external_count() {
    node_counts old_counts = ptr->counts.load();
    node_counts new_counts;
    int change_amount = external_count - 2;
    do {
        new_counts = old_counts;
        new_counts.internal_count += change_amount;
        --new_counts.external_ptrs;
    } while (ptr->counts.compare_exchange_strong(old_counts, new_counts));

    if (!new_counts.internal_count && !new_counts.external_ptrs) {
        delete ptr;
    }
}

template <class T>
void lock_free_queue<T>::set_new_tail(counted_node_ptr& old_tail,
                                      counted_node_ptr& new_tail) {
    node* const old_ptr = old_tail.ptr;
    while (!tail.compare_exchange_weak(old_tail, new_tail) &&
           old_tail.ptr == old_ptr)
        ;
    if (old_tail.ptr == old_ptr) {
        old_tail.free_external_count();
    } else {
        old_tail.free_reference();
    }
}

template <class T>
void lock_free_queue<T>::do_push(std::unique_ptr<T> new_data) {
    // unique_ptr to make sure exceptions won't cause leaks
    counted_node_ptr new_next(new node);
    counted_node_ptr old_tail = tail.load();

    for (;;) {
        increase_external_count(tail, old_tail);
        T* old_data = nullptr;
        counted_node_ptr old_next;
        if (old_tail.ptr->data.compare_exchange_strong(old_data,
                                                       new_data.get())) {
            if (!old_tail.ptr->next.compare_exchange_strong(old_next,
                                                            new_next)) {
                delete new_next.ptr;
                new_next = old_next;
            }
            set_new_tail(old_tail, new_next);
            new_data.release();
            break;
        } else {
            if (old_tail.ptr->next.compare_exchange_strong(old_next,
                                                           new_next)) {
                old_next = new_next;
                new_next.ptr = new node;
            }
            set_new_tail(old_tail, old_next);
        }
    }
}

template <class T> void lock_free_queue<T>::push(const T& data) {
    return do_push(std::make_unique<T>(data));
}

template <class T> void lock_free_queue<T>::push(T&& data) {
    return do_push(std::make_unique<T>(std::move(data)));
}

template <class T> std::unique_ptr<T> lock_free_queue<T>::pop() {
    counted_node_ptr old_head = head.load();
    for (;;) {
        increase_external_count(head, old_head);
        if (old_head.ptr == tail.load().ptr) {
            old_head.free_reference();
            return nullptr;
        } else if (head.compare_exchange_strong(old_head, old_head.ptr->next)) {
            old_head.free_external_count();
            return std::unique_ptr<T>(old_head.ptr->data.load());
        }
        old_head.free_reference();
    }
}

template <class T> bool lock_free_queue<T>::pop(T& value) {
    counted_node_ptr old_head = head.load();
    for (;;) {
        increase_external_count(head, old_head);
        if (old_head.ptr == tail.load().ptr) {
            old_head.free_reference();
            return false;
        } else if (head.compare_exchange_strong(old_head, old_head.ptr->next)) {
            old_head.free_external_count();
            value = std::move(*old_head.ptr->data.load());
            return true;
        }
        old_head.free_reference();
    }
}
#endif // GUARD_LOCK_FREE_QUEUE_H

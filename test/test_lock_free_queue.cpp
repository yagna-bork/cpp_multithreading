#include "../include/lock_free_queue.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <iostream>
#include <memory>
#include <thread>
#include <utility>
#include <vector>

void push_const_ref_worker(lock_free_queue<int>& queue,
                           const std::vector<int>& nums) {
    for (const int& n : nums) {
        queue.push(n);
    }
}

void push_rvalue_worker(lock_free_queue<int>& queue, std::vector<int>& nums) {
    for (int& n : nums) {
        queue.push(std::move(n));
    }
}

void test_push_const_ref() {
    const std::size_t num_items_to_add = 1e6;
    const std::size_t num_hardware_threads =
        std::thread::hardware_concurrency();
    const std::size_t num_threads =
        num_hardware_threads != 0 ? num_hardware_threads : 2;
    lock_free_queue<int> queue;

    std::vector<std::vector<int>> thread_inputs(num_threads);
    for (int i = 0; i != num_items_to_add; i++) {
        thread_inputs[i % num_threads].push_back(i);
    }

    std::vector<std::thread> threads;
    for (int i = 0; i != num_threads; i++) {
        threads.emplace_back(push_const_ref_worker, std::ref(queue),
                             std::ref(thread_inputs[i]));
    }
    std::for_each(threads.begin(), threads.end(), &std::thread::join);

    std::vector<char> item_added(num_items_to_add, false);
    std::unique_ptr<int> item;
    while ((item = queue.pop())) {
        item_added[*item] = true;
    }

    bool pass = std::all_of(item_added.begin(), item_added.end(),
                            [](bool was_added) { return was_added; });
    if (pass) {
        std::cout << "test_push_const_ref(): PASSED\n";
    } else {
        std::cout << "test_push_const_ref(): FAILED\n";
    }
}

void test_push_rvalue() {
    const std::size_t num_items_to_add = 1e6;
    const std::size_t num_hardware_threads =
        std::thread::hardware_concurrency();
    const std::size_t num_threads =
        num_hardware_threads != 0 ? num_hardware_threads : 2;
    lock_free_queue<int> queue;

    std::vector<std::vector<int>> thread_inputs(num_threads);
    for (int i = 0; i != num_items_to_add; i++) {
        thread_inputs[i % num_threads].push_back(i);
    }

    std::vector<std::thread> threads;
    for (int i = 0; i != num_threads; i++) {
        threads.emplace_back(push_rvalue_worker, std::ref(queue),
                             std::ref(thread_inputs[i]));
    }
    std::for_each(threads.begin(), threads.end(), &std::thread::join);

    std::vector<char> item_added(num_items_to_add, false);
    std::unique_ptr<int> item;
    while ((item = queue.pop())) {
        item_added[*item] = true;
    }

    bool pass = std::all_of(item_added.begin(), item_added.end(),
                            [](bool was_added) { return was_added; });
    if (pass) {
        std::cout << "test_push_rvalue(): PASSED\n";
    } else {
        std::cout << "test_push_rvalue(): FAILED\n";
    }
}

void pop_worker_unique_ptr(lock_free_queue<int>& queue,
                           std::vector<char>& items_seen) {
    std::unique_ptr<int> item;
    while ((item = queue.pop())) {
        items_seen[*item] = true;
    }
}

void pop_worker_reference(lock_free_queue<int>& queue,
                          std::vector<char>& items_seen) {
    int item;
    while (queue.pop(item)) {
        items_seen[item] = true;
    }
}

void test_pop_unique_ptr() {
    const std::size_t num_items_to_add = 1e6;
    const std::size_t num_hardware_threads =
        std::thread::hardware_concurrency();
    const std::size_t num_threads =
        num_hardware_threads != 0 ? num_hardware_threads : 2;
    lock_free_queue<int> queue;

    for (int i = 0; i != num_items_to_add; i++) {
        queue.push(i);
    }

    std::vector<std::thread> threads;
    std::vector<char> items_seen(num_items_to_add, false);
    for (int i = 0; i != num_threads; i++) {
        threads.emplace_back(pop_worker_unique_ptr, std::ref(queue),
                             std::ref(items_seen));
    }
    std::for_each(threads.begin(), threads.end(), &std::thread::join);

    bool pass = std::all_of(items_seen.begin(), items_seen.end(),
                            [](bool was_added) { return was_added; });
    if (pass) {
        std::cout << "test_pop_unique_ptr(): PASSED\n";
    } else {
        std::cout << "test_pop_unique_ptr(): FAILED\n";
    }
}

void test_pop_reference() {
    const std::size_t num_items_to_add = 1e6;
    const std::size_t num_hardware_threads =
        std::thread::hardware_concurrency();
    const std::size_t num_threads =
        num_hardware_threads != 0 ? num_hardware_threads : 2;
    lock_free_queue<int> queue;

    for (int i = 0; i != num_items_to_add; i++) {
        queue.push(i);
    }

    std::vector<std::thread> threads;
    std::vector<char> items_seen(num_items_to_add, false);
    for (int i = 0; i != num_threads; i++) {
        threads.emplace_back(pop_worker_reference, std::ref(queue),
                             std::ref(items_seen));
    }
    std::for_each(threads.begin(), threads.end(), &std::thread::join);

    bool pass = std::all_of(items_seen.begin(), items_seen.end(),
                            [](bool was_added) { return was_added; });
    if (pass) {
        std::cout << "test_pop_reference(): PASSED\n";
    } else {
        std::cout << "test_pop_reference(): FAILED\n";
    }
}

void test_push_and_pop() {
    const std::size_t num_items_to_add = 1e6;
    const std::size_t num_hardware_threads =
        std::thread::hardware_concurrency();
    const std::size_t num_threads =
        std::min(num_hardware_threads, std::size_t(2));
    lock_free_queue<int> queue;

    std::size_t num_push_threads = std::ceil(num_threads / 2.0);
    std::vector<std::vector<int>> push_thread_inputs(num_push_threads);
    for (int i = 0; i != num_items_to_add; i++) {
        push_thread_inputs[i % num_push_threads].push_back(i);
    }

    std::vector<std::thread> threads;
    std::vector<char> items_seen(num_items_to_add, false);
    for (int i = 0; i != num_threads; i++) {
        if (i % 2 == 0) {
            threads.emplace_back(push_const_ref_worker, std::ref(queue),
                                 std::ref(push_thread_inputs[i]));
        } else {
            threads.emplace_back(pop_worker_unique_ptr, std::ref(queue),
                                 std::ref(items_seen));
        }
    }
    std::for_each(threads.begin(), threads.end(), &std::thread::join);
    pop_worker_unique_ptr(queue, items_seen); // cleanup thread

    bool pass = std::all_of(items_seen.begin(), items_seen.end(),
                            [](bool was_added) { return was_added; });
    if (pass) {
        std::cout << "test_push_and_pop(): PASSED\n";
    } else {
        std::cout << "test_push_and_pop(): FAILED\n";
    }
}

int main(int argc, char* argv[]) {
    test_push_const_ref();
    test_push_rvalue();
    test_pop_unique_ptr();
    test_pop_reference();
    test_push_and_pop();
}

#include "../include/thread_pool.h"
#include <future>
#include <iostream>
#include <vector>

int square(int n) { return n * n; }

std::vector<int> square_range(int beg, int end, thread_pool& pool) {
    if (beg >= end) {
        return {};
    }
    std::vector<std::future<int>> futures;
    futures.reserve(end - beg);
    for (int i = beg; i != end - 1; i++) {
        futures.push_back(pool.submit([i]() { return square(i); }));
    }
    int last_result = square(end - 1);

    std::vector<int> res;
    res.reserve(end - beg);
    for (std::future<int>& f : futures) {
        while (f.wait_for(std::chrono::seconds(0)) ==
               std::future_status::timeout) {
            pool.run_pending_task();
        }
        res.push_back(f.get());
    }
    res.push_back(last_result);
    return res;
}

int main(int argc, char* argv[]) {
    int iters = 1e6;
    int step = 1e2;
    thread_pool th_pool;
    std::vector<std::future<std::vector<int>>> futures;
    for (int i = 0; i != iters; i += step) {
        futures.push_back(th_pool.submit([i, step, &th_pool]() {
            return square_range(i, i + step, th_pool);
        }));
    }

    int i = 0;
    for (std::future<std::vector<int>>& fut : futures) {
        std::vector<int> res = fut.get();
        for (int n : res) {
            if (i * i != n) {
                std::cout << "test_thread_pool(): FAILED\n";
                return 0;
            }
            ++i;
        }
    }
    std::cout << "test_thread_pool(): PASSED\n";
    return 0;
}

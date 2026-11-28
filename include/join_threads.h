#ifndef GUARD_JOIN_THREADS_H
#define GUARD_JOIN_THREADS_H
#include <iostream>
#include <thread>
#include <vector>

class join_threads {
public:
    join_threads(std::vector<std::thread>& threads) : threads(threads) {}

    ~join_threads() {
        for (std::thread& t : threads) {
            if (t.joinable()) {
                t.join();
            }
        }
    }

private:
    std::vector<std::thread>& threads;
};
#endif // !GUARD_JOIN_THREADS_H

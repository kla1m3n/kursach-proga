#include "ach_test_support/allocation_counter.hpp"
#include "achievements/containers/list.hpp"
#include "achievements/containers/vector.hpp"
#include "achievements/manager.hpp"
#include "achievements/memory/resources.hpp"
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <format>
#include <iostream>
#include <list>
#include <new>
#include <thread>

namespace {
using Clock = std::chrono::steady_clock;
constinit std::atomic<long> checksum{0};
template <class F> void measure(const std::string &name, int run, F work) {
    allocations = 0;
    tracking = true;
    auto begin = Clock::now();
    work();
    auto end = Clock::now();
    tracking = false;
    std::cout << std::format(
        "{},{},{},{},{}\n", name, run,
        std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count(),
        allocations.load(), checksum.load());
}
template <class C> void fill(C &c) {
    for (long i = 0; i < 10000; ++i)
        c.push_back(i);
    long sum = 0;
    for (long x : c)
        sum += x;
    checksum = sum;
}
} // namespace
int main() {
    std::cout << "scenario,run,microseconds,ordinary_new_calls,checksum\n";
    for (int run = 1; run <= 5; ++run) {
        measure("std_vector", run, [] {
            std::vector<long> c;
            fill(c);
        });
        measure("my_vector", run, [] {
            ach::MyVector<long> c;
            fill(c);
        });
        measure("std_list", run, [] {
            std::list<long> c;
            fill(c);
        });
        measure("my_list_std_allocator", run, [] {
            ach::MyList<long> c;
            fill(c);
        });
        measure("my_list_pool", run, [] {
            ach::MyList<long, ach::ResourceAllocator<long, ach::PoolResource>> c;
            fill(c);
        });
        measure("my_vector_arena", run, [] {
            ach::MyVector<long, ach::ResourceAllocator<long, ach::ArenaResource>> c;
            fill(c);
        });
        for (int n : {1, 2, 4, 8})
            measure("events_" + std::to_string(n) + "_threads", run, [n] {
                ach::Manager m;
                {
                    std::vector<std::jthread> threads;
                    for (int t = 0; t < n; ++t)
                        threads.emplace_back([&m, n] {
                            for (int i = 0; i < 8000 / n; ++i)
                                (void)m.event(ach::Kill{});
                        });
                }
                checksum = m.find("killer_100")->kills;
            });
    }
}

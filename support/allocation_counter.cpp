#include "ach_test_support/allocation_counter.hpp"
#include <cstdlib>
#include <new>

constinit std::atomic<long> allocations{0};
constinit std::atomic<bool> tracking{false};
constinit std::atomic<long> outstanding{0};
// Separate translation unit prevents compiler inlining from misidentifying paired new/delete.
void *operator new(std::size_t n) {
    if (void *p = std::malloc(n == 0 ? 1 : n)) {
        outstanding.fetch_add(1);
        if (tracking.load())
            allocations.fetch_add(1);
        return p;
    }
    throw std::bad_alloc();
}
void operator delete(void *p) noexcept {
    if (p)
        outstanding.fetch_sub(1);
    std::free(p);
}
void operator delete(void *p, std::size_t) noexcept {
    if (p)
        outstanding.fetch_sub(1);
    std::free(p);
}
void *operator new[](std::size_t n) { return ::operator new(n); }
void operator delete[](void *p) noexcept { ::operator delete(p); }
void operator delete[](void *p, std::size_t) noexcept { ::operator delete(p); }

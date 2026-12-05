#pragma once
#include <atomic>
extern std::atomic<long> allocations;
extern std::atomic<bool> tracking;
extern std::atomic<long> outstanding;

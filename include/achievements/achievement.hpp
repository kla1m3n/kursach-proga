#pragma once
#include "rules.hpp"
#include <atomic>
#include <string>

namespace ach {
struct State {
    std::atomic<long> kills{0};
    std::atomic<long> best_seconds{0};
    std::atomic<bool> unlocked{false};
    std::atomic<long> unlock_count{0};
};
// The description is immutable; only State changes when events arrive.
class Achievement {
  public:
    explicit Achievement(Definition d)
        : id(d.id), name(d.name), description(d.description), criteria(d.criteria),
          evaluate(d.evaluate) {}
    const std::string id, name, description, criteria;
    State state;
    bool (*const evaluate)(Stats) noexcept;
};
// A plain, independent snapshot: no atomics and no ownership of the live object.
struct View {
    std::string id, name, description, criteria;
    long kills, best_seconds;
    bool unlocked;
    long unlock_count;
};
} // namespace ach

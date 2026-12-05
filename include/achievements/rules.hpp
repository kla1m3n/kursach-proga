#pragma once
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <string_view>
#include <tuple>

namespace ach {
struct Stats {
    long kills = 0;
    long best_seconds = 0; // 0 means no completed level.
};

template <long Target> struct KillCount {
    static_assert(Target > 0);
    constexpr bool operator()(Stats s) const noexcept { return s.kills >= Target; }
};
template <long Limit> struct CompleteWithin {
    static_assert(Limit > 0);
    constexpr bool operator()(Stats s) const noexcept {
        return s.best_seconds > 0 && s.best_seconds <= Limit;
    }
};
template <class R>
concept Criterion = requires(const R r, Stats s) {
    { r(s) } noexcept -> std::same_as<bool>;
};
template <class E>
concept KillEventLike = requires(const E e) {
    { e.count } -> std::convertible_to<long>;
};
template <class C>
concept IterableStore = requires(C c) {
    typename C::value_type;
    { c.size() } noexcept -> std::convertible_to<std::size_t>;
    { c.begin() } -> std::input_or_output_iterator;
    { c.end() } -> std::input_or_output_iterator;
};

// FNV-1a is deterministic, including during constant evaluation.
constexpr std::uint64_t id_hash(std::string_view text) noexcept {
    std::uint64_t value = 14695981039346656037ULL;
    for (unsigned char c : text) {
        value ^= c;
        value *= 1099511628211ULL;
    }
    return value;
}
constexpr bool valid_id(std::string_view id) noexcept {
    if (id.empty() || id.size() > 64)
        return false;
    for (char c : id)
        if (!(c >= 'a' && c <= 'z') && !(c >= '0' && c <= '9') && c != '_')
            return false;
    return true;
}
constexpr long saturating_add(long current, long delta) noexcept {
    if (delta <= 0)
        return current;
    return current > std::numeric_limits<long>::max() - delta ? std::numeric_limits<long>::max()
                                                              : current + delta;
}
template <Criterion R> constexpr bool check(R rule, Stats stats) noexcept { return rule(stats); }
struct Definition {
    std::string_view id, name, description, criteria;
    bool (*evaluate)(Stats) noexcept;
};
inline constexpr auto definitions =
    std::make_tuple(Definition{"first_kill", "First blood", "Defeat one enemy", "KillCount >= 1",
                               +[](Stats s) noexcept { return check(KillCount<1>{}, s); }},
                    Definition{"killer_100", "Killer", "Defeat 100 enemies", "KillCount >= 100",
                               +[](Stats s) noexcept { return check(KillCount<100>{}, s); }},
                    Definition{"speedrunner", "Speedrunner", "Complete a level in 120 seconds",
                               "CompleteWithin <= 120",
                               +[](Stats s) noexcept { return check(CompleteWithin<120>{}, s); }});
consteval bool valid_definitions() {
    bool ok = true;
    std::apply([&](auto... d) { ((ok = ok && valid_id(d.id)), ...); }, definitions);
    return ok;
}
static_assert(valid_definitions());
static_assert(Criterion<KillCount<100>> && !Criterion<int>);
static_assert(check(KillCount<100>{}, Stats{100, 0}));
static_assert(!check(KillCount<100>{}, Stats{99, 0}));
static_assert(check(CompleteWithin<120>{}, Stats{0, 120}));
static_assert(id_hash("killer_100") != id_hash("first_kill"));
static_assert(saturating_add(98, 2) == 100);
} // namespace ach

#pragma once
#include "rules.hpp"
#include <tuple>

namespace ach {
// Конкретные достижения этой версии. Общие алгоритмы проверок находятся в rules.hpp.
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
} // namespace ach

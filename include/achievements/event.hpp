#pragma once
#include "rules.hpp"
#include <variant>

namespace ach {
struct Kill {
    long count = 1;
};
struct Complete {
    long seconds = 0;
};
using Event = std::variant<Kill, Complete>;
static_assert(KillEventLike<Kill> && !KillEventLike<Complete>);
} // namespace ach

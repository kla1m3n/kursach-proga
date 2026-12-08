#pragma once
#include <expected>
#include <string>

namespace ach {
struct Error {
    std::string message;
};
template <class T> using Result = std::expected<T, Error>;
} // namespace ach

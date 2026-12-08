#pragma once
#include "achievements/achievement.hpp"
#include "achievements/result.hpp"
#include <filesystem>
#include <vector>

// Private library interface. Boost and platform headers stay in json_store.cpp.
namespace ach::detail {
// Read and validate a full snapshot in catalog order. Missing entries use defaults.
Result<std::vector<View>> read_state(const std::filesystem::path &path);
Result<void> write_state(const std::filesystem::path &path, const std::vector<View> &snapshot);
} // namespace ach::detail

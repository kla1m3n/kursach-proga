#pragma once
#include "rules.hpp"
#include <atomic>
#include <expected>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace ach {
struct Error {
    std::string message;
};
template <class T> using Result = std::expected<T, Error>;
struct Kill {
    long count = 1;
};
struct Complete {
    long seconds = 0;
};
using Event = std::variant<Kill, Complete>;
static_assert(KillEventLike<Kill> && !KillEventLike<Complete>);
struct State {
    std::atomic<long> kills{0};
    std::atomic<long> best_seconds{0};
    std::atomic<bool> unlocked{false};
    std::atomic<long> unlock_count{0};
};
class Achievement {
  public:
    explicit Achievement(Definition d)
        : id(d.id), name(d.name), description(d.description), criteria(d.criteria),
          evaluate(d.evaluate) {}
    const std::string id, name, description, criteria;
    State state;
    bool (*const evaluate)(Stats) noexcept;
};
struct View {
    std::string id, name, description, criteria;
    long kills, best_seconds;
    bool unlocked;
    long unlock_count;
};
class Manager {
  public:
    Manager();
    ~Manager();
    Manager(const Manager &) = delete;
    Manager &operator=(const Manager &) = delete;
    Manager(Manager &&) noexcept;
    Manager &operator=(Manager &&) noexcept;
    Result<std::vector<std::string>> event(Event event);
    Result<void> load(const std::filesystem::path &path);
    Result<void> save(const std::filesystem::path &path) const;
    std::vector<View> list() const;
    std::optional<View> find(std::string_view id) const;
    // Const shared ownership: caller can retain an achievement across load().
    std::shared_ptr<const Achievement> active(std::string_view id) const;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace ach

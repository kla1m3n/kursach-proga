#pragma once
#include "achievement.hpp"
#include "event.hpp"
#include "result.hpp"
#include <filesystem>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

namespace ach {
class Manager {
  public:
    Manager();
    ~Manager();
    Manager(const Manager &) = delete;
    Manager &operator=(const Manager &) = delete;
    Manager(Manager &&) noexcept;
    Manager &operator=(Manager &&) noexcept;
    // Возвращает id только тех достижений, которые открылись этим вызовом.
    Result<std::vector<std::string>> event(Event event);
    // При ошибке чтения/проверки текущий прогресс остаётся прежним.
    Result<void> load(const std::filesystem::path &path);
    Result<void> save(const std::filesystem::path &path) const;
    // Независимые согласованные снимки для вывода и дальнейшей обработки.
    std::vector<View> list() const;
    std::optional<View> find(std::string_view id) const;
    // Const shared ownership: caller can retain an achievement across load().
    std::shared_ptr<const Achievement> active(std::string_view id) const;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace ach

#include "achievements/manager.hpp"
#include "achievements/catalog.hpp"
#include "achievements/containers/vector.hpp"
#include "achievements/memory/resources.hpp"
#include "persistence/json_store.hpp"
#include <algorithm>
#include <exception>
#include <mutex>
#include <shared_mutex>

namespace ach {
namespace {
using Store = MyVector<std::shared_ptr<Achievement>,
                       ResourceAllocator<std::shared_ptr<Achievement>, PoolResource>>;
static_assert(IterableStore<Store>);
static_assert(std::random_access_iterator<Store::iterator>);
Store make_store() {
    Store result;
    std::apply([&](auto... d) { (result.push_back(std::make_shared<Achievement>(d)), ...); },
               definitions);
    return result;
}
View view(const Achievement &a) {
    return {a.id,
            a.name,
            a.description,
            a.criteria,
            a.state.kills.load(),
            a.state.best_seconds.load(),
            a.state.unlocked.load(),
            a.state.unlock_count.load()};
}
void add_kills(std::atomic<long> &counter, long delta) {
    auto old = counter.load();
    while (!counter.compare_exchange_weak(old, saturating_add(old, delta))) {
    }
}
void set_best(std::atomic<long> &counter, long seconds) {
    auto old = counter.load();
    while ((old == 0 || seconds < old) && !counter.compare_exchange_weak(old, seconds)) {
    }
}
std::vector<View> snapshot(const Store &items) {
    std::vector<View> result;
    result.reserve(items.size());
    for (const auto &a : items)
        result.push_back(view(*a));
    return result;
}
} // namespace
struct Manager::Impl {
    mutable std::shared_mutex gate;
    Store items = make_store();
    Impl() {
        // Initialize the native lock before publishing it to worker threads.
        // This also avoids a lazy-initialization race seen with MinGW winpthreads.
        std::unique_lock initialize(gate);
    }
};
Manager::Manager() : impl_(std::make_unique<Impl>()) {}
Manager::~Manager() = default;
Manager::Manager(Manager &&) noexcept = default;
Manager &Manager::operator=(Manager &&) noexcept = default;

Result<std::vector<std::string>> Manager::event(Event event_value) {
    const bool valid = std::visit(
        [](auto e) {
            if constexpr (KillEventLike<decltype(e)>)
                return e.count > 0;
            else
                return e.seconds > 0;
        },
        event_value);
    if (!valid)
        return std::unexpected(Error{"Event value must be positive"});
    // Shared lock: events run concurrently; save/load/list acquire an exclusive lock.
    std::shared_lock lock(impl_->gate);
    std::vector<std::string> unlocked;
    unlocked.reserve(impl_->items.size());
    for (auto &a : impl_->items) {
        std::visit(
            [&](auto e) {
                if constexpr (KillEventLike<decltype(e)>)
                    add_kills(a->state.kills, e.count);
                else
                    set_best(a->state.best_seconds, e.seconds);
            },
            event_value);
        Stats stats{a->state.kills.load(), a->state.best_seconds.load()};
        bool expected = false;
        if (a->evaluate(stats) && a->state.unlocked.compare_exchange_strong(expected, true)) {
            a->state.unlock_count.fetch_add(1);
            unlocked.push_back(a->id);
        }
    }
    return unlocked;
}
std::vector<View> Manager::list() const {
    std::unique_lock lock(impl_->gate);
    return snapshot(impl_->items);
}
std::optional<View> Manager::find(std::string_view id) const {
    auto items = list();
    auto it = std::find_if(items.begin(), items.end(), [&](const View &v) { return v.id == id; });
    if (it == items.end())
        return std::nullopt;
    return *it;
}
std::shared_ptr<const Achievement> Manager::active(std::string_view id) const {
    std::shared_lock lock(impl_->gate);
    for (const auto &a : impl_->items)
        if (a->id == id)
            return a;
    return {};
}
Result<void> Manager::save(const std::filesystem::path &path) const {
    try {
        // Keep saves serialized and the snapshot consistent with events and load().
        std::unique_lock lock(impl_->gate);
        return detail::write_state(path, snapshot(impl_->items));
    } catch (const std::exception &e) {
        return std::unexpected(Error{e.what()});
    }
}
Result<void> Manager::load(const std::filesystem::path &path) {
    try {
        auto saved = detail::read_state(path);
        if (!saved)
            return std::unexpected(saved.error());
        auto next = make_store();
        for (const auto &v : *saved) {
            for (auto &a : next) {
                if (a->id != v.id)
                    continue;
                a->state.kills = v.kills;
                a->state.best_seconds = v.best_seconds;
                a->state.unlocked = v.unlocked;
                a->state.unlock_count = v.unlock_count;
                break;
            }
        }
        // Parsing/validation happen before the lock; only the final replacement commits state.
        std::unique_lock lock(impl_->gate);
        impl_->items.swap(next);
        return {};
    } catch (const std::exception &e) {
        return std::unexpected(Error{e.what()});
    }
}
} // namespace ach

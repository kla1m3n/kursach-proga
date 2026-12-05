#include "achievements/manager.hpp"
#include "achievements/list.hpp"
#include "achievements/memory.hpp"
#include "achievements/vector.hpp"
#include <algorithm>
#include <boost/container_hash/hash.hpp>
#include <boost/property_tree/json_parser.hpp>
#include <boost/property_tree/ptree.hpp>
#include <fstream>
#include <mutex>
#include <shared_mutex>
#include <stdexcept>
#include <unordered_set>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace ach {
namespace {
using Store = MyVector<std::shared_ptr<Achievement>,
                       ResourceAllocator<std::shared_ptr<Achievement>, PoolResource>>;
static_assert(IterableStore<Store>);
static_assert(std::random_access_iterator<Store::iterator>);
static_assert(std::bidirectional_iterator<MyList<std::string>::iterator>);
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
void require_keys(const boost::property_tree::ptree &tree,
                  std::initializer_list<std::string_view> names) {
    std::unordered_set<std::string> seen;
    for (const auto &[key, node] : tree) {
        (void)node;
        if (std::find(names.begin(), names.end(), key) == names.end() || !seen.insert(key).second)
            throw std::runtime_error("Unknown or duplicate JSON key: " + key);
    }
    for (auto key : names)
        if (!seen.contains(std::string(key)))
            throw std::runtime_error("Missing JSON key: " + std::string(key));
}
template <class T> T scalar(const boost::property_tree::ptree &tree, const char *key) {
    if (!tree.get_child(key).empty())
        throw std::runtime_error("Expected a scalar value");
    return tree.get<T>(key);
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
    std::vector<View> result;
    for (const auto &a : impl_->items)
        result.push_back(view(*a));
    return result;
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
    auto temporary = path;
    temporary += ".tmp";
    bool created = false;
    try {
        std::unique_lock lock(impl_->gate);
        if (std::filesystem::exists(temporary))
            throw std::runtime_error("Temporary file already exists");
        boost::property_tree::ptree root, array;
        for (const auto &a : impl_->items) {
            auto v = view(*a);
            boost::property_tree::ptree node;
            node.put("id", v.id);
            node.put("name", v.name);
            node.put("description", v.description);
            node.put("criteria", v.criteria);
            node.put("state.kills", v.kills);
            node.put("state.best_seconds", v.best_seconds);
            node.put("state.unlocked", v.unlocked);
            node.put("state.unlock_count", v.unlock_count);
            array.push_back({"", node});
        }
        root.add_child("achievements", array);
        std::ofstream output(temporary, std::ios::binary);
        if (!output)
            throw std::runtime_error("Cannot create save file");
        created = true;
        boost::property_tree::write_json(output, root);
        output.flush();
        if (!output)
            throw std::runtime_error("Cannot write save file");
        output.close();
        if (!output)
            throw std::runtime_error("Cannot close save file");
#ifdef _WIN32
        if (!MoveFileExW(temporary.c_str(), path.c_str(),
                         MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            throw std::runtime_error("Cannot replace save file");
#else
        std::filesystem::rename(temporary, path);
#endif
        return {};
    } catch (const std::exception &e) {
        if (created) {
            std::error_code ec;
            std::filesystem::remove(temporary, ec);
        }
        return std::unexpected(Error{e.what()});
    }
}
Result<void> Manager::load(const std::filesystem::path &path) {
    try {
        boost::property_tree::ptree root;
        std::ifstream input(path, std::ios::binary);
        if (!input)
            throw std::runtime_error("Cannot open state file");
        boost::property_tree::read_json(input, root);
        require_keys(root, {"achievements"});
        auto next = make_store();
        std::unordered_set<std::string, boost::hash<std::string>> ids;
        const auto &array = root.get_child("achievements");
        if (array.empty())
            throw std::runtime_error("Achievements array must not be empty");
        for (const auto &[key, node] : array) {
            if (!key.empty())
                throw std::runtime_error("Expected achievements array");
            require_keys(node, {"id", "name", "description", "criteria", "state"});
            auto id = scalar<std::string>(node, "id");
            if (!ids.insert(id).second)
                throw std::runtime_error("Duplicate achievement id");
            auto it =
                std::find_if(next.begin(), next.end(), [&](const auto &a) { return a->id == id; });
            if (it == next.end())
                throw std::runtime_error("Unknown achievement id: " + id);
            auto &a = **it;
            if (scalar<std::string>(node, "name") != a.name ||
                scalar<std::string>(node, "description") != a.description ||
                scalar<std::string>(node, "criteria") != a.criteria)
                throw std::runtime_error("Achievement definition differs from compiled catalog");
            const auto &state = node.get_child("state");
            // best_seconds and unlock_count are optional for the example from the assignment.
            for (const auto &[field, value] : state) {
                (void)value;
                if (field != "kills" && field != "best_seconds" && field != "unlocked" &&
                    field != "unlock_count")
                    throw std::runtime_error("Unknown state field");
                if (state.count(field) != 1)
                    throw std::runtime_error("Duplicate state field");
            }
            long kills = scalar<long>(state, "kills");
            long seconds =
                state.get_child_optional("best_seconds") ? scalar<long>(state, "best_seconds") : 0;
            bool unlocked = scalar<bool>(state, "unlocked");
            long count = state.get_child_optional("unlock_count")
                             ? scalar<long>(state, "unlock_count")
                             : (unlocked ? 1 : 0);
            if (kills < 0 || seconds < 0 || count != (unlocked ? 1 : 0) ||
                a.evaluate({kills, seconds}) != unlocked)
                throw std::runtime_error("Inconsistent achievement state");
            a.state.kills = kills;
            a.state.best_seconds = seconds;
            a.state.unlocked = unlocked;
            a.state.unlock_count = count;
        }
        std::unique_lock lock(impl_->gate);
        impl_->items.swap(next); // Commit only after the whole document has passed validation.
        return {};
    } catch (const std::exception &e) {
        return std::unexpected(Error{e.what()});
    }
}
} // namespace ach

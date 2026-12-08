#include "json_store.hpp"
#include "achievements/catalog.hpp"
#include <algorithm>
#include <boost/container_hash/hash.hpp>
#include <boost/property_tree/json_parser.hpp>
#include <boost/property_tree/ptree.hpp>
#include <fstream>
#include <stdexcept>
#include <unordered_set>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace ach::detail {
namespace {
std::vector<View> default_snapshot() {
    std::vector<View> result;
    const auto append = [&](const Definition &d) {
        result.push_back({std::string(d.id), std::string(d.name), std::string(d.description),
                          std::string(d.criteria), 0, 0, false, 0});
    };
    std::apply([&](const auto &...d) { (append(d), ...); }, definitions);
    return result;
}
bool meets_criterion(std::string_view id, Stats stats) {
    bool result = false;
    const auto check_definition = [&](const Definition &d) {
        if (d.id == id)
            result = d.evaluate(stats);
    };
    std::apply([&](const auto &...d) { (check_definition(d), ...); }, definitions);
    return result;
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

Result<void> write_state(const std::filesystem::path &path, const std::vector<View> &snapshot) {
    auto temporary = path;
    temporary += ".tmp";
    bool created = false;
    try {
        if (std::filesystem::exists(temporary))
            throw std::runtime_error("Temporary file already exists");
        boost::property_tree::ptree root, array;
        for (const auto &v : snapshot) {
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
Result<std::vector<View>> read_state(const std::filesystem::path &path) {
    try {
        boost::property_tree::ptree root;
        std::ifstream input(path, std::ios::binary);
        if (!input)
            throw std::runtime_error("Cannot open state file");
        boost::property_tree::read_json(input, root);
        require_keys(root, {"achievements"});
        auto next = default_snapshot();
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
                std::find_if(next.begin(), next.end(), [&](const auto &a) { return a.id == id; });
            if (it == next.end())
                throw std::runtime_error("Unknown achievement id: " + id);
            auto &a = *it;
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
                meets_criterion(a.id, {kills, seconds}) != unlocked)
                throw std::runtime_error("Inconsistent achievement state");
            a.kills = kills;
            a.best_seconds = seconds;
            a.unlocked = unlocked;
            a.unlock_count = count;
        }
        return next;
    } catch (const std::exception &e) {
        return std::unexpected(Error{e.what()});
    }
}
} // namespace ach::detail

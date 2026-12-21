#include "achievements/manager.hpp"
#include "catch_include.hpp"
#include <atomic>
#include <fstream>
#include <latch>
#include <limits>
#include <thread>

namespace {
struct File {
    std::filesystem::path path = "test_state.json";
    ~File() {
        std::error_code ec;
        std::filesystem::remove(path, ec);
        auto tmp = path;
        tmp += ".tmp";
        std::filesystem::remove(tmp, ec);
    }
};
void text(const std::filesystem::path &path, const std::string &value) {
    std::ofstream out(path);
    out << value;
}
std::string read(const std::filesystem::path &path) {
    std::ifstream input(path);
    return {std::istreambuf_iterator<char>(input), {}};
}
} // namespace
TEST_CASE("Catalog and lookup") {
    ach::Manager m;
    REQUIRE(m.list().size() == 3);
    REQUIRE_FALSE(m.find("missing"));
    REQUIRE_FALSE(m.active("missing"));
    REQUIRE(m.active("killer_100").use_count() == 2);
    REQUIRE_FALSE(m.find("killer_100")->unlocked);
}
TEST_CASE("Boundary 99 100 101 and exactly one unlock") {
    ach::Manager m;
    REQUIRE(m.event(ach::Kill{99})->size() == 1);
    REQUIRE_FALSE(m.find("killer_100")->unlocked);
    REQUIRE(m.event(ach::Kill{1})->at(0) == "killer_100");
    REQUIRE(m.event(ach::Kill{1})->empty());
    REQUIRE(m.find("killer_100")->kills == 101);
    REQUIRE(m.find("killer_100")->unlock_count == 1);
}
TEST_CASE("Exactly 100 individual kills") {
    ach::Manager m;
    long notifications = 0;
    for (int i = 0; i < 100; ++i) {
        // Keep the expected/vector alive on GCC 13 as well as newer C++23 compilers.
        auto result = m.event(ach::Kill{});
        for (const auto &id : *result)
            if (id == "killer_100")
                ++notifications;
    }
    REQUIRE(notifications == 1);
    REQUIRE(m.find("killer_100")->unlock_count == 1);
}
TEST_CASE("Speed rule boundaries and best time") {
    ach::Manager m;
    REQUIRE(m.event(ach::Complete{121})->empty());
    REQUIRE(m.event(ach::Complete{120})->size() == 1);
    REQUIRE(m.event(ach::Complete{119})->empty());
    REQUIRE(m.event(ach::Complete{150})->empty());
    REQUIRE(m.find("speedrunner")->best_seconds == 119);
    REQUIRE(m.find("speedrunner")->unlock_count == 1);
}
TEST_CASE("Invalid events and saturation") {
    ach::Manager m;
    REQUIRE_FALSE(m.event(ach::Kill{0}));
    REQUIRE_FALSE(m.event(ach::Kill{-1}));
    REQUIRE_FALSE(m.event(ach::Complete{0}));
    REQUIRE_FALSE(m.event(ach::Complete{-1}));
    REQUIRE(m.find("killer_100")->kills == 0);
    REQUIRE(m.event(ach::Kill{std::numeric_limits<long>::max()}));
    REQUIRE(m.event(ach::Kill{2}));
    REQUIRE(m.find("killer_100")->kills == std::numeric_limits<long>::max());
}
TEST_CASE("Parallel counters notifications snapshots") {
    ach::Manager m;
    std::atomic<long> notifications{0};
    std::latch start(8);
    {
        std::vector<std::jthread> workers;
        for (int t = 0; t < 8; ++t)
            workers.emplace_back([&] {
                start.arrive_and_wait();
                for (int i = 0; i < 250; ++i) {
                    auto result = m.event(ach::Kill{});
                    for (const auto &id : *result)
                        if (id == "killer_100")
                            ++notifications;
                    // Any concurrent event can win the rule's one-time transition.
                    auto completion = m.event(ach::Complete{100});
                    for (const auto &id : *completion)
                        if (id == "killer_100")
                            ++notifications;
                }
            });
    }
    REQUIRE(notifications == 1);
    REQUIRE(m.find("killer_100")->kills == 2000);
    REQUIRE(m.find("killer_100")->unlock_count == 1);
    REQUIRE(m.find("speedrunner")->best_seconds == 100);
}
TEST_CASE("Round trip replacement and shared lifetime") {
    File f;
    ach::Manager m;
    auto old = m.active("killer_100");
    REQUIRE(m.event(ach::Kill{100}));
    REQUIRE(m.event(ach::Complete{95}));
    REQUIRE(m.save(f.path));
    REQUIRE(m.save(f.path));
    REQUIRE(m.load(f.path));
    REQUIRE(old != m.active("killer_100"));
    REQUIRE(old->state.kills == 100);
    REQUIRE(m.find("speedrunner")->best_seconds == 95);
    REQUIRE(m.event(ach::Kill{})->empty());
    REQUIRE(m.find("killer_100")->unlock_count == 1);
    ach::Manager moved(std::move(m));
    ach::Manager assigned;
    assigned = std::move(moved);
    REQUIRE(assigned.list().size() == 3);
}
TEST_CASE("Errors preserve live state") {
    File f;
    ach::Manager m;
    REQUIRE(m.event(ach::Kill{42}));
    for (const auto &value :
         {"{", "{}", "{\"achievements\":[]}", "{\"achievements\":{\"x\":{}}}"}) {
        text(f.path, value);
        REQUIRE_FALSE(m.load(f.path));
        REQUIRE(m.find("killer_100")->kills == 42);
    }
    REQUIRE_FALSE(m.load("no_such_directory/file.json"));
    REQUIRE_FALSE(m.save("no_such_directory/file.json"));
    text("test_state.json.tmp", "busy");
    REQUIRE_FALSE(m.save(f.path));
    REQUIRE(read("test_state.json.tmp") == "busy");
}
TEST_CASE("Reject corrupt schema and inconsistent state") {
    File f;
    ach::Manager m;
    REQUIRE(m.save(f.path));
    const auto original = read(f.path);
    const std::vector<std::pair<std::string, std::string>> changes = {
        {"first_kill", "unknown_id"},
        {"First blood", "Wrong name"},
        {"Defeat one enemy", "Wrong description"},
        {"KillCount >= 1", "Wrong rule"},
        {"\"kills\": \"0\"", "\"kills\": \"-1\""},
        {"\"best_seconds\": \"0\"", "\"best_seconds\": \"-1\""},
        {"\"unlocked\": \"false\"", "\"unlocked\": \"true\""},
        {"\"unlock_count\": \"0\"", "\"unlock_count\": \"2\""},
        {"\"kills\": \"0\"", "\"kills\": {}"},
        {"\"kills\": \"0\"", "\"kills\": \"no\""},
        {"\"kills\": \"0\"", "\"other\": \"0\""},
        {"\"kills\": \"0\"", "\"kills\": \"0\", \"kills\": \"0\""},
        {"\"id\": \"first_kill\"", "\"id\": \"first_kill\", \"id\": \"first_kill\""},
        {"\"name\": \"First blood\",", ""},
        {"killer_100", "first_kill"}};
    for (const auto &[from, to] : changes) {
        auto bad = original;
        const auto pos = bad.find(from);
        REQUIRE(pos != std::string::npos);
        bad.replace(pos, from.size(), to);
        text(f.path, bad);
        REQUIRE_FALSE(m.load(f.path));
    }
}
TEST_CASE("Legacy optional fields") {
    File f;
    text(
        f.path,
        R"({"achievements":[{"id":"killer_100","name":"Killer","description":"Defeat 100 enemies","criteria":"KillCount >= 100","state":{"kills":42,"unlocked":false}}]})");
    ach::Manager m;
    REQUIRE(m.load(f.path));
    REQUIRE(m.find("killer_100")->kills == 42);
    REQUIRE(m.find("first_kill")->kills == 0);
}
TEST_CASE("Concurrent save produces loadable state") {
    File f;
    ach::Manager m;
    std::jthread worker([&] {
        for (int i = 0; i < 500; ++i)
            (void)m.event(ach::Kill{});
    });
    for (int i = 0; i < 5; ++i) {
        REQUIRE(m.save(f.path));
        ach::Manager reader;
        REQUIRE(reader.load(f.path));
    }
}

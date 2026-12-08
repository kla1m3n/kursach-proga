#include "command_line.hpp"
#include "achievements/manager.hpp"
#include <charconv>
#include <format>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace ach::cli {
namespace {
void usage() {
    std::cout << "Achievements manager\n"
              << "  achievements [--state FILE] list\n"
              << "  achievements [--state FILE] event kill [COUNT]\n"
              << "  achievements [--state FILE] event complete SECONDS\n"
              << "  achievements [--state FILE] load FILE\n"
              << "  achievements [--state FILE] save FILE\n"
              << "  achievements [--state FILE] reset\n"
              << "  achievements [--state FILE] shell\n"
              << "Commands change state.json by default. shell: help or quit.\n";
}
long number(const std::string &value) {
    long result = 0;
    auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), result);
    if (error != std::errc{} || end != value.data() + value.size() || result <= 0)
        throw std::runtime_error("Expected a positive integer");
    return result;
}
void checked(ach::Result<void> result) {
    if (!result)
        throw std::runtime_error(result.error().message);
}
void command(ach::Manager &manager, const std::vector<std::string> &args,
             const std::filesystem::path &state) {
    if (args.empty())
        return;
    const auto &cmd = args[0];
    if (cmd == "help" && args.size() == 1) {
        usage();
        return;
    }
    if (cmd == "list" && args.size() == 1) {
        for (const auto &v : manager.list())
            std::cout << std::format("{} | {} | kills={} best_seconds={} | {} (unlocks={})\n", v.id,
                                     v.name, v.kills, v.best_seconds,
                                     v.unlocked ? "UNLOCKED" : "locked", v.unlock_count);
    } else if (cmd == "load" && args.size() == 2) {
        checked(manager.load(args[1]));
        checked(manager.save(state));
        std::cout << "State loaded\n";
    } else if (cmd == "save" && args.size() == 2) {
        checked(manager.save(args[1]));
        std::cout << "State saved\n";
    } else if (cmd == "reset" && args.size() == 1) {
        manager = ach::Manager{};
        checked(manager.save(state));
        std::cout << "State reset\n";
    } else if (cmd == "event" && args.size() >= 2 && args.size() <= 3) {
        ach::Event event;
        if (args[1] == "kill")
            event = ach::Kill{args.size() == 3 ? number(args[2]) : 1};
        else if (args[1] == "complete" && args.size() == 3)
            event = ach::Complete{number(args[2])};
        else
            throw std::runtime_error("Expected event kill [COUNT] or event complete SECONDS");
        auto result = manager.event(event);
        if (!result)
            throw std::runtime_error(result.error().message);
        checked(manager.save(state));
        for (const auto &id : *result)
            std::cout << "Unlocked: " << id << '\n';
        std::cout << "Event saved\n";
    } else
        throw std::runtime_error("Unknown command or invalid arguments; use help");
}
} // namespace
int run(int argc, char **argv) {
    try {
        std::filesystem::path state = "state.json";
        int first = 1;
        if (argc > 1 && std::string(argv[1]) == "--state") {
            if (argc < 4)
                throw std::runtime_error("--state requires a file and a command");
            state = argv[2];
            first = 3;
        }
        std::vector<std::string> args;
        for (int i = first; i < argc; ++i)
            args.emplace_back(argv[i]);
        if (args.empty() || (args.size() == 1 && (args[0] == "help" || args[0] == "--help"))) {
            usage();
            return 0;
        }
        ach::Manager manager;
        // Explicit load and reset can recover from a broken default state file.
        if (args[0] != "load" && args[0] != "reset" && std::filesystem::exists(state))
            checked(manager.load(state));
        if (args.size() == 1 && args[0] == "shell") {
            std::cout << "Interactive mode. Type help or quit.\n";
            std::string line;
            while (std::cout << "> " && std::getline(std::cin, line)) {
                if (line == "quit")
                    break;
                std::istringstream input(line);
                std::vector<std::string> words;
                std::string word;
                while (input >> word)
                    words.push_back(word);
                try {
                    command(manager, words, state);
                } catch (const std::exception &e) {
                    std::cerr << "Error: " << e.what() << '\n';
                }
            }
        } else
            command(manager, args, state);
        return 0;
    } catch (const std::exception &e) {
        std::cerr << "Error: " << e.what() << '\n';
        return 1;
    }
}

} // namespace ach::cli

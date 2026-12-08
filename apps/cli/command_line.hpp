#pragma once

namespace ach::cli {
// Owns command parsing, terminal interaction and conversion of errors to exit codes.
int run(int argc, char **argv);
} // namespace ach::cli

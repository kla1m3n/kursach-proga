// This file is intentionally excluded from the build. Compile it to demonstrate
// a clear concepts diagnostic: g++ -std=c++23 -Iinclude -fsyntax-only docs/concept_error.cpp
#include "achievements/rules.hpp"
struct NotACriterion {};
int main() {
    return ach::check(NotACriterion{}, ach::Stats{});
}

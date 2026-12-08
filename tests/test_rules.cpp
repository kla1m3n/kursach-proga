#include "achievements/rules.hpp"
#include "catch_include.hpp"
#include <limits>
#include <string>

TEST_CASE("Rules constexpr utilities and concepts") {
    REQUIRE(ach::valid_id("killer_100"));
    REQUIRE_FALSE(ach::valid_id(""));
    REQUIRE_FALSE(ach::valid_id("Bad-id"));
    REQUIRE_FALSE(ach::valid_id(std::string(65, 'a')));
    REQUIRE(ach::id_hash("") == 14695981039346656037ULL);
    REQUIRE(ach::saturating_add(5, -1) == 5);
    REQUIRE(ach::saturating_add(std::numeric_limits<long>::max(), 1) ==
            std::numeric_limits<long>::max());
    REQUIRE_FALSE(ach::CompleteWithin<120>{}(ach::Stats{}));
}

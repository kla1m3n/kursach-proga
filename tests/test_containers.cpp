#include "achievements/containers/list.hpp"
#include "achievements/containers/vector.hpp"
#include "achievements/memory/resources.hpp"
#include "achievements/rules.hpp"
#include "catch_include.hpp"
#include <iterator>
#include <stdexcept>
#include <string>

struct Counted {
    static inline int live = 0;
    int value;
    explicit Counted(int v) : value(v) { ++live; }
    Counted(const Counted &v) : value(v.value) { ++live; }
    Counted(Counted &&v) noexcept : value(v.value) { ++live; }
    ~Counted() { --live; }
};
TEST_CASE("Vector growth copy move iterators and lifetime") {
    static_assert(ach::IterableStore<ach::MyVector<int>>);
    static_assert(std::random_access_iterator<ach::MyVector<int>::iterator>);
    {
        ach::MyVector<Counted> v;
        REQUIRE(v.empty());
        REQUIRE(v.begin() == v.end());
        for (int i = 0; i < 100; ++i)
            v.push_back(Counted(i));
        REQUIRE(v.size() == 100);
        auto copy = v;
        auto moved = std::move(copy);
        REQUIRE(copy.empty());
        v = moved;
        v = v;
        REQUIRE(v.at(99).value == 99);
        REQUIRE_THROWS_AS(v.at(100), std::out_of_range);
        const auto &cv = v;
        REQUIRE(cv.at(0).value == 0);
        REQUIRE(cv[1].value == 1);
        REQUIRE_THROWS_AS(cv.at(100), std::out_of_range);
        REQUIRE(std::distance(cv.begin(), cv.end()) == 100);
        v.clear();
        REQUIRE(v.empty());
    }
    REQUIRE(Counted::live == 0);
    ach::MyVector<std::string> strings;
    for (int i = 0; i < 4; ++i)
        strings.push_back("hello");
    strings.push_back(strings[0]);
    REQUIRE(strings[4] == "hello");
    strings.reserve(1);
}
struct Throws {
    static inline bool fail = false;
    Throws() = default;
    Throws(const Throws &) {
        if (fail)
            throw std::runtime_error("copy failed");
    }
    Throws(Throws &&) noexcept(false) {}
};
TEST_CASE("Vector reallocation strong guarantee for throwing copy") {
    ach::MyVector<Throws> v;
    v.push_back(Throws{});
    Throws::fail = true;
    REQUIRE_THROWS(v.reserve(20));
    REQUIRE(v.size() == 1);
    REQUIRE_THROWS(ach::MyVector<Throws>(v));
    Throws::fail = false;
}
TEST_CASE("List bidirectional traversal erase and pool allocator") {
    using A = ach::ResourceAllocator<int, ach::PoolResource>;
    static_assert(ach::IterableStore<ach::MyList<int, A>>);
    static_assert(std::bidirectional_iterator<ach::MyList<int>::iterator>);
    auto pool = std::make_shared<ach::PoolResource>();
    ach::MyList<int, A> list{A(pool)};
    REQUIRE(list.begin() == list.end());
    for (int i = 0; i < 1000; ++i)
        list.push_back(i);
    REQUIRE(list.size() == 1000);
    auto p = list.end();
    --p;
    REQUIRE(*p == 999);
    REQUIRE(*p-- == 999);
    REQUIRE(*p == 998);
    p = list.begin();
    REQUIRE(*p++ == 0);
    REQUIRE(*p == 1);
    REQUIRE(*list.erase(list.begin()) == 1);
    REQUIRE(list.erase(list.end()) == list.end());
    long sum = 0;
    for (int x : list)
        sum += x;
    REQUIRE(sum == 499500);
    list.clear();
    REQUIRE(list.empty());
    auto allocations = pool->upstream_calls();
    list.push_back(1);
    REQUIRE(pool->upstream_calls() == allocations);
}

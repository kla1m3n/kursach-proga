#include "../benchmarks/allocation_counter.hpp"
#include "achievements/list.hpp"
#include "achievements/memory.hpp"
#include "achievements/pointers.hpp"
#include "achievements/rules.hpp"
#include "achievements/vector.hpp"
#include "catch_include.hpp"
#include <algorithm>
#include <limits>
#include <string>
#include <thread>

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
TEST_CASE("Arena pool alignment oversized allocation and exhaustion") {
    auto arena = std::make_shared<ach::ArenaResource>(128);
    ach::ResourceAllocator<int, ach::ArenaResource> alloc(arena);
    auto *p = std::allocator_traits<decltype(alloc)>::allocate(alloc, 4);
    REQUIRE(reinterpret_cast<std::uintptr_t>(p) % alignof(int) == 0);
    alloc.deallocate(p, 4);
    REQUIRE_THROWS_AS(arena->allocate(256), std::bad_alloc);
    REQUIRE(arena->is_equal(*arena));
    ach::ArenaResource other;
    REQUIRE_FALSE(arena->is_equal(other));
    ach::MyVector<int, decltype(alloc)> v(alloc);
    v.push_back(5);
    REQUIRE(v[0] == 5);
    ach::PoolResource pool;
    auto *large = pool.allocate(1024, 64);
    REQUIRE(reinterpret_cast<std::uintptr_t>(large) % 64 == 0);
    pool.deallocate(large, 1024, 64);
    REQUIRE(pool.is_equal(pool));
    REQUIRE_FALSE(pool.is_equal(other));
    REQUIRE(arena->upstream_calls() == 1);
    REQUIRE_THROWS_AS(alloc.allocate(std::numeric_limits<std::size_t>::max()),
                      std::bad_array_new_length);
}
TEST_CASE("Unique ownership transfer and custom deleter") {
    int deleted = 0;
    auto deleter = [&](int *p) {
        ++deleted;
        delete p;
    };
    {
        ach::MyUniquePtr<int, decltype(deleter)> p(new int(7), deleter);
        REQUIRE(*p == 7);
        auto q = std::move(p);
        REQUIRE_FALSE(p);
        REQUIRE(*q == 7);
        auto *raw = q.release();
        REQUIRE_FALSE(q);
        q.reset(raw);
        q.reset(raw);
    }
    REQUIRE(deleted == 1);
    ach::MyUniquePtr<std::string> a(new std::string("abc")), b;
    b = std::move(a);
    REQUIRE(b->size() == 3);
    auto *alias = &b;
    b = std::move(*alias);
    REQUIRE(*b == "abc");
}
TEST_CASE("Shared weak refcount move reset and final destruction") {
    int deleted = 0;
    ach::MyWeakPtr<int> weak;
    REQUIRE(weak.expired());
    REQUIRE_FALSE(weak.lock());
    {
        ach::MySharedPtr<int> a(new int(42), [&](int *p) {
            ++deleted;
            delete p;
        });
        weak = ach::MyWeakPtr<int>(a);
        auto weak_copy = weak;
        auto weak_move = std::move(weak_copy);
        auto b = a;
        REQUIRE(a.use_count() == 2);
        auto c = weak_move.lock();
        REQUIRE(c.use_count() == 3);
        REQUIRE(*c == 42);
        auto moved = std::move(c);
        REQUIRE_FALSE(c);
        b = moved;
        b = b;
        REQUIRE(*b.operator->() == 42);
        b.reset();
        moved.reset();
        REQUIRE(a.use_count() == 1);
    }
    REQUIRE(deleted == 1);
    REQUIRE(weak.expired());
    REQUIRE_FALSE(weak.lock());
    ach::MySharedPtr<int> null(nullptr);
    REQUIRE(null.use_count() == 0);
}
TEST_CASE("Shared pointer copies can live in different threads") {
    ach::MySharedPtr<int> p(new int(9));
    std::atomic<int> total{0};
    {
        std::vector<std::jthread> threads;
        for (int i = 0; i < 8; ++i)
            threads.emplace_back([p, &total] {
                for (int j = 0; j < 100; ++j) {
                    auto copy = p;
                    total += *copy;
                }
            });
    }
    REQUIRE(total == 7200);
    REQUIRE(p.use_count() == 1);
}
TEST_CASE("RAII returns all tracked ordinary allocations") {
    const auto before = outstanding.load();
    {
        ach::MyUniquePtr<int> unique(new int(1));
        ach::MySharedPtr<int> shared(new int(2));
        ach::MyWeakPtr<int> weak(shared);
        auto copy = shared;
        ach::MyVector<std::string> vector;
        for (int i = 0; i < 100; ++i)
            vector.push_back(std::string(100, 'a'));
        ach::MyList<std::string, ach::ResourceAllocator<std::string, ach::PoolResource>> list;
        for (int i = 0; i < 100; ++i)
            list.push_back(std::string(100, 'b'));
        ach::MyVector<int, ach::ResourceAllocator<int, ach::ArenaResource>> arena;
        arena.push_back(1);
    }
    const auto after = outstanding.load();
    REQUIRE(after == before);
}

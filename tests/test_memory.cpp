#include "ach_test_support/allocation_counter.hpp"
#include "achievements/containers/list.hpp"
#include "achievements/containers/vector.hpp"
#include "achievements/memory/resources.hpp"
#include "achievements/memory/smart_pointers.hpp"
#include "catch_include.hpp"
#include <atomic>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <thread>
#include <vector>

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

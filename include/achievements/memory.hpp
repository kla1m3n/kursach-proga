#pragma once
#include <array>
#include <cstddef>
#include <limits>
#include <memory>
#include <memory_resource>
#include <new>
#include <utility>
#include <vector>

namespace ach {
// Own arena: aligned bump allocation, memory is reclaimed when the arena dies.
class ArenaResource final : public std::pmr::memory_resource {
  public:
    explicit ArenaResource(std::size_t bytes = 1024 * 1024)
        : storage_(std::make_unique<std::byte[]>(bytes)), capacity_(bytes) {}
    std::size_t upstream_calls() const noexcept { return 1; }

  private:
    void *do_allocate(std::size_t bytes, std::size_t alignment) override {
        void *p = storage_.get() + used_;
        auto space = capacity_ - used_;
        if (!std::align(alignment, bytes, p, space))
            throw std::bad_alloc();
        used_ = static_cast<std::size_t>(static_cast<std::byte *>(p) - storage_.get()) + bytes;
        return p;
    }
    void do_deallocate(void *, std::size_t, std::size_t) override {}
    bool do_is_equal(const std::pmr::memory_resource &other) const noexcept override {
        return this == &other;
    }
    std::unique_ptr<std::byte[]> storage_;
    std::size_t capacity_, used_ = 0;
};
// Own fixed-slot pool; oversized and over-aligned allocations go upstream.
class PoolResource final : public std::pmr::memory_resource {
    static constexpr std::size_t slot_size = 128, slots = 128;
    struct alignas(std::max_align_t) Block {
        std::array<std::byte, slot_size * slots> bytes;
    };
    struct Free {
        Free *next;
    };

  public:
    std::size_t upstream_calls() const noexcept { return upstream_calls_; }

  private:
    void *do_allocate(std::size_t bytes, std::size_t alignment) override {
        if (bytes > slot_size || alignment > alignof(Block)) {
            ++upstream_calls_;
            return std::pmr::new_delete_resource()->allocate(bytes, alignment);
        }
        if (!free_) {
            auto block = std::make_unique<Block>();
            auto *start = block->bytes.data();
            blocks_.push_back(std::move(block));
            ++upstream_calls_;
            for (std::size_t i = 0; i < slots; ++i)
                free_ = std::construct_at(reinterpret_cast<Free *>(start + i * slot_size), free_);
        }
        auto *p = free_;
        free_ = p->next;
        std::destroy_at(p);
        return p;
    }
    void do_deallocate(void *p, std::size_t bytes, std::size_t alignment) override {
        if (bytes > slot_size || alignment > alignof(Block))
            std::pmr::new_delete_resource()->deallocate(p, bytes, alignment);
        else
            free_ = std::construct_at(static_cast<Free *>(p), free_);
    }
    bool do_is_equal(const std::pmr::memory_resource &other) const noexcept override {
        return this == &other;
    }
    std::vector<std::unique_ptr<Block>> blocks_;
    Free *free_ = nullptr;
    std::size_t upstream_calls_ = 0;
};
// Shared lifetime enables allocator rebinding for list nodes.
template <class T, class Resource> struct ResourceAllocator {
    using value_type = T;
    std::shared_ptr<Resource> resource;
    ResourceAllocator() : resource(std::make_shared<Resource>()) {}
    explicit ResourceAllocator(std::shared_ptr<Resource> r) : resource(std::move(r)) {}
    template <class U>
    ResourceAllocator(const ResourceAllocator<U, Resource> &a) : resource(a.resource) {}
    T *allocate(std::size_t n) {
        if (n > std::numeric_limits<std::size_t>::max() / sizeof(T))
            throw std::bad_array_new_length();
        return static_cast<T *>(resource->allocate(n * sizeof(T), alignof(T)));
    }
    void deallocate(T *p, std::size_t n) noexcept {
        resource->deallocate(p, n * sizeof(T), alignof(T));
    }
    template <class U> bool operator==(const ResourceAllocator<U, Resource> &a) const noexcept {
        return resource == a.resource;
    }
};
} // namespace ach

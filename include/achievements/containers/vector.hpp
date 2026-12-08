#pragma once
#include <algorithm>
#include <memory>
#include <stdexcept>
#include <utility>

namespace ach {
// Educational vector: contiguous storage, geometric growth, allocator_traits.
template <class T, class Alloc = std::allocator<T>> class MyVector {
    using Traits = std::allocator_traits<Alloc>;

  public:
    using value_type = T;
    using iterator = T *;
    using const_iterator = const T *;
    explicit MyVector(Alloc a = {}) : alloc_(std::move(a)) {}
    ~MyVector() { release(); }
    MyVector(const MyVector &other)
        : alloc_(Traits::select_on_container_copy_construction(other.alloc_)) {
        try {
            reserve(other.size_);
            for (const auto &x : other)
                push_back(x);
        } catch (...) {
            release();
            throw;
        }
    }
    MyVector(MyVector &&other) noexcept
        : alloc_(std::move(other.alloc_)), data_(std::exchange(other.data_, nullptr)),
          size_(std::exchange(other.size_, 0)), capacity_(std::exchange(other.capacity_, 0)) {}
    MyVector &operator=(MyVector other) {
        swap(other);
        return *this;
    }
    void swap(MyVector &other) noexcept {
        // This educational container swaps the allocator with its storage.
        using std::swap;
        swap(alloc_, other.alloc_);
        swap(data_, other.data_);
        swap(size_, other.size_);
        swap(capacity_, other.capacity_);
    }
    void reserve(std::size_t n) {
        if (n <= capacity_)
            return;
        if (n > Traits::max_size(alloc_))
            throw std::length_error("MyVector capacity");
        T *next = Traits::allocate(alloc_, n);
        std::size_t built = 0;
        try {
            for (; built < size_; ++built)
                Traits::construct(alloc_, next + built, std::move_if_noexcept(data_[built]));
        } catch (...) {
            while (built)
                Traits::destroy(alloc_, next + --built);
            Traits::deallocate(alloc_, next, n);
            throw;
        }
        for (std::size_t i = 0; i < size_; ++i)
            Traits::destroy(alloc_, data_ + i);
        if (data_)
            Traits::deallocate(alloc_, data_, capacity_);
        data_ = next;
        capacity_ = n;
    }
    template <class U> void push_back(U &&item) {
        // Temporary also makes push_back(v[0]) safe during reallocation.
        T value(std::forward<U>(item));
        if (size_ == capacity_) {
            const auto maximum = Traits::max_size(alloc_);
            if (size_ == maximum)
                throw std::length_error("MyVector full");
            reserve(capacity_ == 0 ? 4 : (capacity_ > maximum / 2 ? maximum : capacity_ * 2));
        }
        Traits::construct(alloc_, data_ + size_, std::move(value));
        ++size_;
    }
    void clear() noexcept {
        while (size_)
            Traits::destroy(alloc_, data_ + --size_);
    }
    T &at(std::size_t i) {
        if (i >= size_)
            throw std::out_of_range("MyVector index");
        return data_[i];
    }
    const T &at(std::size_t i) const {
        if (i >= size_)
            throw std::out_of_range("MyVector index");
        return data_[i];
    }
    T &operator[](std::size_t i) noexcept { return data_[i]; }
    const T &operator[](std::size_t i) const noexcept { return data_[i]; }
    iterator begin() noexcept { return data_; }
    iterator end() noexcept { return size_ ? data_ + size_ : data_; }
    const_iterator begin() const noexcept { return data_; }
    const_iterator end() const noexcept { return size_ ? data_ + size_ : data_; }
    std::size_t size() const noexcept { return size_; }
    bool empty() const noexcept { return size_ == 0; }

  private:
    void release() noexcept {
        clear();
        if (data_)
            Traits::deallocate(alloc_, data_, capacity_);
    }
    Alloc alloc_;
    T *data_ = nullptr;
    std::size_t size_ = 0, capacity_ = 0;
};
} // namespace ach

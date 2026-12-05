#pragma once
#include <atomic>
#include <functional>
#include <memory>
#include <utility>

namespace ach {
// Teaching types: single objects only, no arrays, aliasing or converting constructors.
template <class T, class D = std::default_delete<T>> class MyUniquePtr {
  public:
    explicit MyUniquePtr(T *p = nullptr, D d = {}) : ptr_(p), deleter_(std::move(d)) {}
    ~MyUniquePtr() { reset(); }
    MyUniquePtr(const MyUniquePtr &) = delete;
    MyUniquePtr &operator=(const MyUniquePtr &) = delete;
    MyUniquePtr(MyUniquePtr &&p) noexcept : ptr_(p.release()), deleter_(std::move(p.deleter_)) {}
    MyUniquePtr &operator=(MyUniquePtr &&p) noexcept {
        if (this != &p) {
            reset();
            deleter_ = std::move(p.deleter_);
            ptr_ = p.release();
        }
        return *this;
    }
    T *release() noexcept { return std::exchange(ptr_, nullptr); }
    void reset(T *p = nullptr) noexcept {
        if (p != ptr_) {
            auto *old = std::exchange(ptr_, p);
            if (old)
                deleter_(old);
        }
    }
    T *get() const noexcept { return ptr_; }
    T *operator->() const noexcept { return ptr_; }
    T &operator*() const { return *ptr_; }
    explicit operator bool() const noexcept { return ptr_ != nullptr; }

  private:
    T *ptr_;
    [[no_unique_address]] D deleter_;
};
template <class T> struct SharedControl {
    std::atomic<long> strong{1}, weak{1}; // One implicit weak reference while strong > 0.
    T *ptr;
    std::function<void(T *)> deleter;
};
template <class T> class MyWeakPtr;
template <class T> class MySharedPtr {
  public:
    MySharedPtr() = default;
    template <class D = std::default_delete<T>> explicit MySharedPtr(T *p, D deleter = {}) {
        if (!p)
            return;
        try {
            cb_ = new SharedControl<T>{{1}, {1}, p, deleter};
        } catch (...) {
            deleter(p);
            throw;
        }
    }
    ~MySharedPtr() { reset(); }
    MySharedPtr(const MySharedPtr &p) noexcept : cb_(p.cb_) {
        if (cb_)
            ++cb_->strong;
    }
    MySharedPtr(MySharedPtr &&p) noexcept : cb_(std::exchange(p.cb_, nullptr)) {}
    MySharedPtr &operator=(MySharedPtr p) noexcept {
        swap(p);
        return *this;
    }
    void swap(MySharedPtr &p) noexcept { std::swap(cb_, p.cb_); }
    void reset() noexcept {
        auto *cb = std::exchange(cb_, nullptr);
        if (cb && cb->strong.fetch_sub(1) == 1) {
            cb->deleter(cb->ptr);
            if (cb->weak.fetch_sub(1) == 1)
                delete cb;
        }
    }
    T *get() const noexcept { return cb_ ? cb_->ptr : nullptr; }
    T *operator->() const noexcept { return get(); }
    T &operator*() const { return *get(); }
    long use_count() const noexcept { return cb_ ? cb_->strong.load() : 0; }
    explicit operator bool() const noexcept { return get() != nullptr; }

  private:
    SharedControl<T> *cb_ = nullptr;
    friend class MyWeakPtr<T>;
};
template <class T> class MyWeakPtr {
  public:
    MyWeakPtr() = default;
    MyWeakPtr(const MySharedPtr<T> &p) noexcept : cb_(p.cb_) {
        if (cb_)
            ++cb_->weak;
    }
    MyWeakPtr(const MyWeakPtr &p) noexcept : cb_(p.cb_) {
        if (cb_)
            ++cb_->weak;
    }
    MyWeakPtr(MyWeakPtr &&p) noexcept : cb_(std::exchange(p.cb_, nullptr)) {}
    MyWeakPtr &operator=(MyWeakPtr p) noexcept {
        std::swap(cb_, p.cb_);
        return *this;
    }
    ~MyWeakPtr() { reset(); }
    void reset() noexcept {
        auto *p = std::exchange(cb_, nullptr);
        if (p && p->weak.fetch_sub(1) == 1)
            delete p;
    }
    bool expired() const noexcept { return !cb_ || cb_->strong.load() == 0; }
    MySharedPtr<T> lock() const noexcept {
        MySharedPtr<T> result;
        if (!cb_)
            return result;
        long n = cb_->strong.load();
        while (n > 0) {
            if (cb_->strong.compare_exchange_weak(n, n + 1)) {
                result.cb_ = cb_;
                break;
            }
        }
        return result;
    }

  private:
    SharedControl<T> *cb_ = nullptr;
};
} // namespace ach

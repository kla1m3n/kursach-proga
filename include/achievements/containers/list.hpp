#pragma once
#include <iterator>
#include <memory>
#include <utility>

namespace ach {
template <class T, class Alloc = std::allocator<T>> class MyList {
    struct Link {
        Link *prev = this;
        Link *next = this;
    };
    struct Node : Link {
        explicit Node(T v) : value(std::move(v)) {}
        T value;
    };
    using NodeAlloc = typename std::allocator_traits<Alloc>::template rebind_alloc<Node>;
    using Traits = std::allocator_traits<NodeAlloc>;

  public:
    using value_type = T;
    class iterator {
      public:
        using iterator_category = std::bidirectional_iterator_tag;
        using iterator_concept = std::bidirectional_iterator_tag;
        using value_type = T;
        using difference_type = std::ptrdiff_t;
        using pointer = T *;
        using reference = T &;
        iterator() = default;
        explicit iterator(Link *p) : p_(p) {}
        reference operator*() const { return static_cast<Node *>(p_)->value; }
        pointer operator->() const { return &**this; }
        iterator &operator++() {
            p_ = p_->next;
            return *this;
        }
        iterator operator++(int) {
            auto old = *this;
            ++*this;
            return old;
        }
        iterator &operator--() {
            p_ = p_->prev;
            return *this;
        }
        iterator operator--(int) {
            auto old = *this;
            --*this;
            return old;
        }
        bool operator==(const iterator &) const = default;

      private:
        Link *p_ = nullptr;
        friend class MyList;
    };
    explicit MyList(Alloc alloc = {}) : alloc_(std::move(alloc)) {}
    ~MyList() { clear(); }
    MyList(const MyList &) = delete;
    MyList &operator=(const MyList &) = delete;
    MyList(MyList &&) = delete;
    MyList &operator=(MyList &&) = delete;
    void push_back(T value) {
        Node *node = Traits::allocate(alloc_, 1);
        try {
            Traits::construct(alloc_, node, std::move(value));
        } catch (...) {
            Traits::deallocate(alloc_, node, 1);
            throw;
        }
        node->prev = root_.prev;
        node->next = &root_;
        root_.prev->next = node;
        root_.prev = node;
        ++size_;
    }
    iterator erase(iterator pos) {
        Link *link = pos.p_;
        if (link == &root_)
            return end();
        auto next = iterator(link->next);
        link->prev->next = link->next;
        link->next->prev = link->prev;
        auto *node = static_cast<Node *>(link);
        Traits::destroy(alloc_, node);
        Traits::deallocate(alloc_, node, 1);
        --size_;
        return next;
    }
    void clear() noexcept {
        while (!empty())
            erase(begin());
    }
    iterator begin() noexcept { return iterator(root_.next); }
    iterator end() noexcept { return iterator(&root_); }
    std::size_t size() const noexcept { return size_; }
    bool empty() const noexcept { return size_ == 0; }

  private:
    NodeAlloc alloc_;
    Link root_;
    std::size_t size_ = 0;
};
} // namespace ach

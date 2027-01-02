#ifndef BUDDY_RESOURCE
#define BUDDY_RESOURCE

#include "BuddyAllocator.h"
#include <cstddef>
#include <memory_resource>
#include <new>
#include <utility>

class BuddyResource : public std::pmr::memory_resource {
public:
    explicit BuddyResource(Buddy_Allocator&& allocator)
        : buddy(std::move(allocator)) {
    }

protected:
    void* do_allocate(std::size_t bytes, std::size_t alignment) override {
        if (alignment > buddy.max_alignment()) {
            throw std::bad_alloc{};
        }
        void* p = buddy.buddy_allocator_alloc(bytes == 0 ? 1 : bytes);
        if (p == nullptr) {
            throw std::bad_alloc{};
        }
        return p;
    }

    void do_deallocate(void* ptr, std::size_t, std::size_t) override {
        buddy.buddy_allocator_free(ptr);
    }

    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override {
        return this == &other;
    }

private:
    Buddy_Allocator buddy;
};

#endif
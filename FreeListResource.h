#ifndef FREE_LIST_RESOURCE
#define FREE_LIST_RESOURCE

#include "FreeListAllocator.h"
#include <cstddef>
#include <memory_resource>
#include <new>
#include <utility>

class FreeListResource : public std::pmr::memory_resource {
public:
    explicit FreeListResource(Free_List_Allocator&& allocator)
        : list(std::move(allocator)) {
    }

    void free_all() { list.free_list_free_all(); }

protected:
    void* do_allocate(std::size_t bytes, std::size_t alignment) override {
        void* p = list.free_list_alloc_align(bytes, alignment);
        if (p == nullptr) {
            throw std::bad_alloc{};
        }
        return p;
    }

    void do_deallocate(void* ptr, std::size_t, std::size_t) override {
        list.free_list_free(ptr);
    }

    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override {
        return this == &other;
    }

private:
    Free_List_Allocator list;
};

#endif
#ifndef STACK_RESOURCE
#define STACK_RESOURCE

#include "StackAllocater.h"
#include <memory_resource>

class StackResource : public std::pmr::memory_resource {

public:
    explicit StackResource(Stack_Allocator& allocator) : stk(std::move(allocator)) {}

protected:
    void* do_allocate(std::size_t bytes, std::size_t alignment) override {
        return stk.stack_alloc_align(bytes, alignment);
    }

    void do_deallocate(void* ptr, std::size_t, std::size_t) override {
        stk.stack_free(ptr);
    }

    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override {
        return this == &other;
    }

private:
    Stack_Allocator stk;
};

#endif

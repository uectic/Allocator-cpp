#ifndef ARENA_RESOURCE
#define ARENA_RESOURCE

#include"ArenaAllocator.h"
#include<memory_resource>

class ArenaResource : public std::pmr::memory_resource {

public:
    explicit ArenaResource(Arena_Allocator& a) : arena(std::move(a)) {}

    void* do_allocate(size_t _Bytes, size_t _Align) {
        return arena.arena_allocate(_Bytes, _Align);
    }
    void do_deallocate(void* _Ptr, size_t _Bytes, size_t _Align) {

    }
    bool do_is_equal(const memory_resource& other) const noexcept {
        return this == &other;
    }

private:
    Arena_Allocator arena;
};

#endif


#ifndef POOL_RESOURCE
#define POOL_RESOURCE

#include "PoolAllocator.h"
#include <memory_resource>

class PoolResource : public std::pmr::memory_resource {

public:
    explicit PoolResource(Pool_Allocator& allocator) : pool(std::move(allocator)) {}

protected:
    void* do_allocate(std::size_t bytes, std::size_t alignment) override {
        if (!pool.fits(bytes, alignment)) throw std::bad_alloc{};
        void* p = pool.pool_allocate();
        if (p == nullptr) throw std::bad_alloc{};
        return p;
    }

    void do_deallocate(void* ptr, std::size_t, std::size_t) override {
        pool.pool_free(ptr);
    }

    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override {
        return this == &other;
    }

private:
    Pool_Allocator pool;
};

#endif

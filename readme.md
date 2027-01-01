# C++ Memory Allocators

Arena, stack, pool and free list allocators in C++17, written to learn memory management. Based on [Ginger Bill's Memory Allocation Strategies](https://www.gingerbill.org/article/2019/02/01/memory-allocation-strategies-001/) series.

## Allocators

| | Arena | Stack | Pool | Free list |
|---|---|---|---|---|
| File | `ArenaAllocator.h` | `StackAllocater.h` | `PoolAllocator.h` | `FreeListAllocator.h` |
| Block size | Any | Any | Fixed | Any |
| Free one block | No | Latest only | Any order | Any order |
| Free everything | `arena_free_all()` | `stack_free_all()` | `pool_free_all()` | `free_list_free_all()` |
| Per-block overhead | Padding | Header and padding | None for block-aligned sizes | Header and padding |

Each owns its buffer and is movable but not copyable. The free list supports first fit and best fit (first fit by default) and merges neighbouring free blocks.

`std::pmr` adapters: `ArenaResource`, `StackResource` and `PoolResource` borrow an allocator. `FreeListResource` takes ownership of it.

## Usage

```cpp
#include <memory>
#include <utility>
#include <vector>
#include "FreeListResource.h"

int main() {
    FreeListResource res(Free_List_Allocator(
        std::make_unique<std::byte[]>(4096), 4096));

    std::pmr::vector<int> v(&res);
    v.push_back(1);
}
```

## Limitations

- Fixed capacity.
- Not thread-safe.
- Double frees are not detected by the pool or free list.
- `create<T>()` objects never have destructors called automatically.
- `PoolResource` can only serve requests that fit in one block.
- Free list freeing is O(n) in the number of free blocks.

## Benchmarks

All results are for 64-byte objects, one thread, MSVC Release x64.

### In-order vs random freeing

10,000 objects, 10 rounds, median of 7 runs. Time per allocate and free.

| Method | In order | Random |
|---|---|---|
| Arena (free all) | 2.3 ns | n/a |
| `new` / `delete` | 34 ns | 46 ns |
| Pool | 14 ns | 14 ns |
| Free list | 13 ns | 2,624 ns |

The free list is about 200 times slower with random frees, because each free walks the list to find the block's position.

### Larger run

100,000 objects, 100 rounds, one run. "Each" frees in allocation order, except the stack, which frees in reverse.

| Method | Total time |
|---|---|
| `new` / `delete` | 544.7 ms |
| Arena | 47.7 ms |
| Stack (free all) | 49.4 ms |
| Pool (free all) | 62.2 ms |
| Stack (each) | 90.2 ms |
| Free list (free all) | 95.3 ms |
| Pool (each) | 110.2 ms |
| Free list (each) | 144.8 ms |

Heap timings varied considerably between runs, so treat speed ratios as rough.

## Next

- Boundary tags and a doubly linked list for constant-time freeing.
- Buddy allocator (Part 6 of the series).

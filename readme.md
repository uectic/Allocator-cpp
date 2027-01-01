# C++ Memory Allocators

Arena, stack and pool allocators in C++17, written to learn memory management. Based on [Ginger Bill's Memory Allocation Strategies](https://www.gingerbill.org/article/2019/02/01/memory-allocation-strategies-001/) series.

## Allocators

| | Arena | Stack | Pool |
|---|---|---|---|
| File | `ArenaAllocator.h` | `StackAllocater.h` | `PoolAllocator.h` |
| Block size | Any | Any | Fixed |
| Free one block | No | Latest only (LIFO) | Any order |
| Free everything | `arena_free_all()` | `stack_free_all()` | `pool_free_all()` |
| Header per block | None | Previous offset and padding | None |

Each owns its buffer and is movable but not copyable. All have `create<T>()`. The arena and stack also have `create_array<T>()`, `mark()`, `rewind()` and resizing.

`ArenaResource`, `StackResource` and `PoolResource` adapt them for `std::pmr` containers.

## Usage

```cpp
#include <memory>
#include "ArenaAllocator.h"
#include "StackAllocater.h"
#include "PoolAllocator.h"

int main() {
    Arena_Allocator arena(std::make_unique<std::byte[]>(1024), 1024);
    int* x = arena.create<int>(1);
    arena.arena_free_all();

    Stack_Allocator stack(std::make_unique<std::byte[]>(1024), 1024);
    void* a = stack.stack_alloc_align(32, 8);
    stack.stack_free(a);

    Pool_Allocator pool(std::make_unique<std::byte[]>(1024), 1024, 64, 8);
    void* b = pool.pool_allocate();
    pool.pool_free(b);
}
```

## Limitations

- Fixed capacity: allocation returns `nullptr` when full.
- Not thread-safe.
- The pool does not detect double frees.
- `PoolResource` can only serve requests that fit in one block.

## Benchmark

100 rounds of 100,000 objects of 64 bytes each, MSVC Release x64. One run.

| Method | Total time | Per object | Speed vs heap |
|---|---|---|---|
| `new` / `delete` | 329.4 ms | about 33 ns | 1x |
| Arena | 44.7 ms | about 4.5 ns | about 7.4x |
| Stack (free all) | 47.1 ms | about 4.7 ns | about 7x |
| Pool (free all) | 63.2 ms | about 6.3 ns | about 5.2x |
| Stack (free each) | 73.7 ms | about 7.4 ns | about 4.5x |
| Pool (free each) | 105.5 ms | about 10.5 ns | about 3.1x |

One size, one thread and simple free patterns, so other workloads will differ.

## Next

Free list allocator (Part 5 of the series).

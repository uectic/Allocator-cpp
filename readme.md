# C++ Memory Allocators

Arena and stack allocators in C++17, written to learn memory management. Based on [Ginger Bill's Memory Allocation Strategies](https://www.gingerbill.org/article/2019/02/01/memory-allocation-strategies-001/) series.

## Allocators

| | Arena | Stack |
|---|---|---|
| File | `ArenaAllocator.h` | `StackAllocater.h` |
| Free one block | No | Latest block only (LIFO) |
| Free everything | `arena_free_all()` | `stack_free_all()` |
| Header per block | None | Previous offset and padding |
| In-place resize | Latest block | Latest block |

Both own their buffer, are movable but not copyable, and provide `create<T>()`, `create_array<T>()`, `mark()` and `rewind()`.

`ArenaResource` and `StackResource` adapt them for `std::pmr` containers.

## Limitations

- Fixed capacity: allocation returns `nullptr` when full.
- Not thread-safe.
- Stack blocks must be freed in reverse order of allocation.
- With `StackResource`, blocks freed out of order are reclaimed only by `stack_free_all()`.

## Benchmark

100 rounds of 100,000 objects of 64 bytes each, MSVC Release x64.

| Method | Total time | Per object | Speed vs heap |
|---|---|---|---|
| `new` / `delete` | 354.3 ms | about 35 ns | 1x |
| Arena | 44.3 ms | about 4.4 ns | about 8x |
| Stack (free each) | 105.1 ms | about 10.5 ns | about 3.4x |
| Stack (free all) | 49.5 ms | about 4.9 ns | about 7x |

One size, one thread and simple free patterns, so other workloads will differ.

## Next

Pool allocator (Part 4 of the series).

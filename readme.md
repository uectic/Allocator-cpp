A small C++17 arena (linear) allocator, written to learn memory management. Based on Ginger Bill's Memory Allocation Strategies series.

An arena hands out memory from one buffer by moving an offset forward, and frees it in bulk.

Features-
1. Aligned allocation from a buffer that the arena owns
2. In-place resize of the latest block (otherwise allocate and copy)
3. create<T>() and create_array<T>() for typed objects
4. mark() and rewind() for temporary allocations
5. std::pmr::memory_resource adapter (ArenaResource)
6. Movable, not copyable

Limitations-
1. Fixed capacity: allocation returns nullptr when full (ArenaResource throws std::bad_alloc).
2. Individual blocks can't be freed.
3. Not thread safe

Benchmark-
100 rounds of 100,000 objects of 64 bytes each, MSVC Release x64.

Method		    Total time	Per object
new / delete	268.4 ms	  about 27 ns
Arena		      27.5 ms	    about 2.7 ns

The arena was about 10 times faster in this test. It covers one size, one thread and bulk freeing, so other workloads will differ.

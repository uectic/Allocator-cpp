#ifndef BUDDY_ALLOCATOR_H
#define BUDDY_ALLOCATOR_H

#include<memory>
#include<cstdint>
#include<cassert>
#include <cstddef>

struct Buddy_Block {
	size_t size;
	bool is_free;
};

inline Buddy_Block* buddy_block_next(Buddy_Block* block) {
	return reinterpret_cast<Buddy_Block*>(reinterpret_cast<uintptr_t>(block) + block->size);
}

inline Buddy_Block* buddy_block_split(Buddy_Block* block, size_t size) {
	if (block != nullptr && size != 0) {
		while (size <= (block->size >> 1)) {
			size_t sz = block->size >> 1;
			block->size = sz;
			block = buddy_block_next(block);
			block->size = sz;
			block->is_free = true;
		}
		if (size <= block->size) {
			return block;
		}
	}
	return nullptr;
}

inline Buddy_Block* buddy_block_find_best(Buddy_Block* head, Buddy_Block* tail, size_t size){
	Buddy_Block* best_block = nullptr;
	Buddy_Block* block = head;
	while (block < tail) {
		if (block->is_free && block->size >= size) {
			if (best_block == nullptr || block->size < best_block->size) {
				best_block = block;
			}
		}
		block = buddy_block_next(block);
	}
	if (best_block != nullptr) {
		return buddy_block_split(best_block, size);
	}
	return nullptr;
}

class Buddy_Allocator {
public:
	explicit Buddy_Allocator(std::unique_ptr<std::byte[]> buf, size_t size, size_t alignment)
		: mem_buf(std::move(buf)) {
		assert(mem_buf != nullptr);
		assert(is_power_of_two(size) && "Size must be a power of two");
		assert(is_power_of_two(alignment) && "Alignment must be a power of two");
		assert(size > sizeof(Buddy_Block));
		assert(is_power_of_two(sizeof(Buddy_Block)) && "Buddy_Block size must be a power of two");
		if (alignment < sizeof(Buddy_Block)) {
			alignment = sizeof(Buddy_Block);
		}
		assert(reinterpret_cast<uintptr_t>(this->mem_buf.get()) % alignment == 0 && "Memory buffer must be aligned to the specified alignment");
		this->head = reinterpret_cast<Buddy_Block*>(this->mem_buf.get());
		this->head->size = size;
		this->head->is_free = true;
		this->tail = buddy_block_next(this->head);
		this->alignment = alignment;
	}

	~Buddy_Allocator() = default;
	Buddy_Allocator(const Buddy_Allocator&) = delete;
	Buddy_Allocator& operator=(const Buddy_Allocator&) = delete;

	Buddy_Allocator(Buddy_Allocator&& other) noexcept
		: mem_buf(std::move(other.mem_buf)), head(other.head), tail(other.tail), alignment(other.alignment) {
		other.head = nullptr;
		other.tail = nullptr;
		other.alignment = 0;
	}

	Buddy_Allocator& operator=(Buddy_Allocator&& other) noexcept {
		if (this != &other) {
			mem_buf = std::move(other.mem_buf);
			head = other.head;
			tail = other.tail;
			alignment = other.alignment;
			other.head = nullptr;
			other.tail = nullptr;
			other.alignment = 0;
		}
		return *this;
	}

	void buddy_allocator_free(void* ptr) {
		if (ptr == nullptr) {
			return;
		}
		assert(reinterpret_cast<uintptr_t>(ptr) >= reinterpret_cast<uintptr_t>(this->head) && "Pointer is out of bounds");
		assert(reinterpret_cast<uintptr_t>(ptr) < reinterpret_cast<uintptr_t>(this->tail) && "Pointer is out of bounds");
		Buddy_Block* block = reinterpret_cast<Buddy_Block*>(reinterpret_cast<uintptr_t>(ptr) - this->alignment);
		block->is_free = true;
		buddy_block_coalescence();
	}

	void* buddy_allocator_alloc(size_t size) {
		auto total = static_cast<size_t>(reinterpret_cast<std::byte*>(tail) -
			reinterpret_cast<std::byte*>(head));
		if (size == 0 || total == 0 || size > total - alignment) {
			return nullptr;
		}
		size_t required_size = buddy_block_size_required(size);
		Buddy_Block* block = buddy_block_find_best(this->head, this->tail, required_size);
		if (block == nullptr) {
			buddy_block_coalescence();
			block = buddy_block_find_best(this->head, this->tail, required_size);
		}
		if (block != nullptr) {
			block->is_free = false;
			return reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(block) + this->alignment);
		}
		return nullptr;
	}	

	size_t max_alignment() const noexcept { return alignment; }

private:
	std::unique_ptr<std::byte[]> mem_buf{};
	Buddy_Block* head{};
	Buddy_Block* tail{};
	size_t alignment{};

	bool is_power_of_two(size_t x) {
		return (x != 0) && ((x & (x - 1)) == 0);
	}

	size_t buddy_block_size_required(size_t size) {
		size_t actual_size = this->alignment;
		size += actual_size;
		while (size > actual_size) {
			actual_size <<= 1;
		}
		return actual_size;
	}

	bool buddy_block_is_left(Buddy_Block* block) {
		return (reinterpret_cast<uintptr_t>(block) - reinterpret_cast<uintptr_t>(this->head)) % (block->size * 2) == 0;
	}

	void buddy_block_coalescence(){
		while (true) {
			Buddy_Block* block = this->head;
			bool no_coalescence = true;
			while (block < tail) {
				Buddy_Block* buddy = buddy_block_next(block);
				if (buddy < tail && block->is_free && buddy->is_free && block->size == buddy->size) {
					if (buddy_block_is_left(block)) {
						block->size <<= 1;
						no_coalescence = false;
					}
				}
				block = buddy_block_next(block);
			}
			if (no_coalescence) {
				return;
			}
		}
	}
};

#endif

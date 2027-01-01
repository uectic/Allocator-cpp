#ifndef POOL_ALLOCATOR
#define POOL_ALLOCATOR


#include<memory>
#include<cassert>
#include<cstring>
#include<cstddef>
#include<cstdint>
#include<new>
#include<utility>

struct Pool_Free_Node {
	Pool_Free_Node* next;
};

class Pool_Allocator {
public:
	Pool_Allocator(std::unique_ptr<std::byte[]> buf, std::size_t len, std::size_t blk_size, std::size_t block_alignment)
		: mem_buf(std::move(buf)), buf_len(mem_buf ? len : 0), block_size(blk_size) {
		uintptr_t initial_start_buf = reinterpret_cast<uintptr_t>(mem_buf.get());
		if (block_alignment < alignof(Pool_Free_Node)) {
			block_alignment = alignof(Pool_Free_Node);
		}
		uintptr_t start_buf = align_forward_ptr(initial_start_buf, block_alignment);
		assert(buf_len >= start_buf - initial_start_buf && "Backing buffer too small");

		buf_len -= static_cast<std::size_t>(start_buf - initial_start_buf);
		block_size = align_forward_size(block_size, block_alignment);
		assert(block_size >= sizeof(Pool_Free_Node) && "Block size too small");
		this->start = reinterpret_cast<std::byte*>(start_buf);
		this->head = nullptr;
		this->block_align = block_alignment;
		pool_free_all();
	}

	~Pool_Allocator() = default;

	Pool_Allocator(const Pool_Allocator&) = delete;
	Pool_Allocator& operator=(const Pool_Allocator&) = delete;

	Pool_Allocator(Pool_Allocator&& rhs) noexcept
		:mem_buf(std::move(rhs.mem_buf)), start(rhs.start), buf_len(rhs.buf_len), block_size(rhs.block_size), head(rhs.head), block_align(rhs.block_align) {
		rhs.mem_buf = nullptr;
		rhs.start = nullptr;
		rhs.buf_len = 0;
		rhs.block_size = 0;
		rhs.head = nullptr;
		rhs.block_align = 0;
	}

	Pool_Allocator& operator=(Pool_Allocator&& rhs) noexcept {
		if (this == &rhs) {
			return *this;
		}
		this->mem_buf = std::move(rhs.mem_buf);
		this->start = rhs.start;
		this->buf_len = rhs.buf_len;
		this->block_size = rhs.block_size;
		this->head = rhs.head;
		this->block_align = rhs.block_align;
		rhs.mem_buf = nullptr;
		rhs.start = nullptr;
		rhs.buf_len = 0;
		rhs.block_size = 0;
		rhs.head = nullptr;
		rhs.block_align = 0;
		return *this;
	}

	void* pool_allocate() {
		if (head == nullptr) {
			return nullptr;
		}
		void* ptr = head;
		head = head->next;
		memset(ptr, 0, block_size);
		return ptr;
	}

	void pool_free(void* ptr) {
		if (ptr == nullptr) {
			return;
		}
		uintptr_t buf = reinterpret_cast<uintptr_t>(start);
		uintptr_t end = buf + (buf_len / block_size) * block_size;
		uintptr_t cur = reinterpret_cast<uintptr_t>(ptr);
		if (!(buf <= cur && cur < end)) {
			assert(0 && "Out of bounds");
			return;
		}
		if ((cur - buf) % block_size != 0) {
			assert(0 && "Invalid pointer");
			return;
		}
		auto node = reinterpret_cast<Pool_Free_Node*>(ptr);
		node->next = head;
		head = node;
	}

	template<typename T, typename... Args>
	T* create(Args&&... args) {
		assert(sizeof(T) <= block_size && "Type size exceeds block size");
		assert(alignof(T) <= block_align && "Type alignment exceeds block alignment");
		void* ptr = pool_allocate();
		if (ptr == nullptr) {
			return nullptr;
		}
		return new(ptr) T(std::forward<Args>(args)...);
	}

	void pool_free_all() {
		std::size_t num_blocks = buf_len / block_size;
		head = nullptr;
		for (std::size_t i = 0; i < num_blocks; ++i) {
			std::byte* block_ptr = start + i * block_size;
			Pool_Free_Node* node = reinterpret_cast<Pool_Free_Node*>(block_ptr);
			node->next = head;
			head = node;
		}
	}

	bool fits(std::size_t bytes, std::size_t align) const noexcept {
		return bytes <= block_size && align <= block_align;
	}

private:
	std::unique_ptr<std::byte[]> mem_buf{};
	std::byte* start{};
	std::size_t buf_len{};
	std::size_t block_size{};
	std::size_t block_align{};
	Pool_Free_Node* head{};

	bool is_power_of_two(std::size_t x) {
		return (x != 0) && ((x & (x - 1)) == 0);
	}

	uintptr_t align_forward_ptr(uintptr_t ptr, std::size_t align) {
		uintptr_t p, a, modulo;
		assert(is_power_of_two(align) && "Alignment must be a power of 2");
		p = ptr;
		a = static_cast<uintptr_t>(align);
		modulo = p & (a - 1);
		if (modulo != 0) {
			p += a - modulo;
		}
		return p;
	}

	std::size_t align_forward_size(std::size_t size, std::size_t align) {
		return reinterpret_cast<std::size_t>(align_forward_ptr(reinterpret_cast<uintptr_t>(size), align));
	}
};

#endif
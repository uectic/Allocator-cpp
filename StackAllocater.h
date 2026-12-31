#ifndef STACK_ALLOCATOR
#define STACK_ALLOCATOR

#include<memory>
#include<stdexcept>
#include<cassert>
#include<algorithm>
#include<cstddef>
#include<cstdint>
#include<cstring> 


struct Stack_Allocation_Header {
	size_t prev_offset{};
	size_t padding{};
};

class Stack_Allocator {

public:
	explicit Stack_Allocator(std::unique_ptr<std::byte[]>buf, size_t len)
		: mem_buf(std::move(buf)), buf_len(mem_buf ? len : 0) {
		cur_offset = 0;
		prev_offset = 0;
	}

	~Stack_Allocator() = default;
	Stack_Allocator(const Stack_Allocator&) = delete;
	Stack_Allocator& operator=(const Stack_Allocator&) = delete;

	Stack_Allocator(Stack_Allocator&& rhs) noexcept
		:mem_buf(std::move(rhs.mem_buf)), buf_len(rhs.buf_len), cur_offset(rhs.cur_offset), prev_offset(rhs.prev_offset){
		rhs.mem_buf = nullptr;
		rhs.buf_len = 0;
		rhs.cur_offset = 0;
		rhs.prev_offset = 0;
	}

	Stack_Allocator& operator=(Stack_Allocator&& rhs) noexcept {
		if (this == &rhs) {
			return *this;
		}
		this->mem_buf = std::move(rhs.mem_buf);
		this->buf_len = rhs.buf_len;
		this->cur_offset = rhs.cur_offset;
		this->prev_offset = rhs.prev_offset;
		rhs.mem_buf = nullptr;
		rhs.buf_len = 0;
		rhs.cur_offset = 0;
		rhs.prev_offset = 0;
		return *this;
	}

	void* stack_alloc_align(size_t size, size_t alignment) {
		uintptr_t cur_addr{}, next_addr{};
		size_t padding;
		Stack_Allocation_Header* header;

		if (!is_power_of_two(alignment)) {
			throw std::runtime_error("Alignment is not power of 2");
		}

		if (alignment < alignof(Stack_Allocation_Header)) {
			alignment = alignof(Stack_Allocation_Header);
		}

		uintptr_t buf = reinterpret_cast<uintptr_t>(mem_buf.get());
		cur_addr = buf + static_cast<uintptr_t>(cur_offset);
		padding = calc_padding_with_header(cur_addr, alignment, sizeof(Stack_Allocation_Header));
		if (padding + size > buf_len - cur_offset) {
			return nullptr;
		}

		next_addr = cur_addr + static_cast<uintptr_t>(padding);
		header = reinterpret_cast<Stack_Allocation_Header*>(next_addr - sizeof(Stack_Allocation_Header));
		header->padding = padding;
		header->prev_offset = prev_offset;

		prev_offset = cur_offset;
		cur_offset += size + padding;

		std::byte* next_ptr = reinterpret_cast<std::byte*>(next_addr);
		memset(next_ptr, 0, size);
		return next_ptr;
	}

	void stack_free_all() {
		cur_offset = 0;
		prev_offset = 0;
	}

	void stack_free(void* ptr) {
		if (ptr != nullptr) {
			uintptr_t buf = reinterpret_cast<uintptr_t>(mem_buf.get());
			uintptr_t end = buf + static_cast<uintptr_t>(buf_len);
			uintptr_t cur = reinterpret_cast<uintptr_t>(ptr);

			if (!(buf + sizeof(Stack_Allocation_Header) <= cur && cur < end)) {
				assert(0 && "Out of bounds");
				return;
			}

			if (cur > buf + static_cast<uintptr_t>(cur_offset)) {
				// double free;
				return;
			}

			Stack_Allocation_Header* header = reinterpret_cast<Stack_Allocation_Header*>(cur - sizeof(Stack_Allocation_Header));
			size_t prev_offset_calc = static_cast<size_t>(cur - header->padding - buf);
			if (prev_offset_calc != prev_offset) {
				assert(0 && "Out of order stack allocator free");
				return;
			}
			cur_offset = prev_offset;
			prev_offset = header->prev_offset;
		}
	}

	void* stack_resize_align(void* ptr, size_t old_size, size_t new_size, size_t alignment) {
		if(ptr == nullptr){
			return stack_alloc_align(new_size, alignment);
		}
		if (new_size == 0) {
			stack_free(ptr);
			return nullptr;
		}
		if (!is_power_of_two(alignment)) {
			throw std::runtime_error("Alignment is not power of 2");
		}
		auto buf = reinterpret_cast<uintptr_t>(mem_buf.get());
		auto cur = reinterpret_cast<uintptr_t>(ptr);
		if (cur < buf + sizeof(Stack_Allocation_Header) || cur > buf + cur_offset) {
			return nullptr;
		}
		size_t data_offset = cur - buf;
		auto* header = reinterpret_cast<Stack_Allocation_Header*>(cur - sizeof(Stack_Allocation_Header));
		bool is_last = data_offset - header->padding == prev_offset;

		if (is_last && cur % alignment == 0) {
			if (new_size > buf_len - data_offset) {
				return nullptr;
			}
			std::size_t new_end = data_offset + new_size;
			if (new_end > cur_offset) {
				std::memset(mem_buf.get() + cur_offset, 0, new_end - cur_offset);
			}
			cur_offset = new_end;
			return ptr;
		}
		size_t copy_size = std::min({ old_size, new_size, cur_offset - data_offset });
		void* new_ptr = stack_alloc_align(new_size, alignment);
		if (new_ptr != nullptr) {
			std::memmove(new_ptr, ptr, copy_size);
		}
		return new_ptr;
	}

	template<typename T, typename... Args>
	T* create(Args&&... args) {
		void* ptr = stack_alloc_align(sizeof(T), alignof(T));
		if (ptr == nullptr) {
			return nullptr;
		}
		return new(ptr) T(std::forward<Args>(args)...);
	}

	template<typename T>
	T* create_array(size_t size) {

		if (size > std::numeric_limits<std::size_t>::max() / sizeof(T)) {
			return nullptr;
		}

		void* ptr = stack_alloc_align(sizeof(T) * size, alignof(T));
		if (ptr == nullptr) {
			return nullptr;
		}
		T* first = static_cast<T*>(ptr);
		std::uninitialized_value_construct_n(first, size);
		return first;
	}

	std::pair<size_t, size_t> mark() {
		return { cur_offset, prev_offset };
	}

	void rewind(std::pair<size_t, size_t>m) {
		assert(m.first <= cur_offset && "mark is ahead of the arena");
		cur_offset = m.first;
		prev_offset = m.second;
	}


private:
	std::unique_ptr<std::byte[]>mem_buf{};
	size_t buf_len{};
	size_t cur_offset{};
	size_t prev_offset{};

	bool is_power_of_two(uintptr_t p) {
		return p != 0 && (p & (p - 1)) == 0;
	}

	size_t calc_padding_with_header(uintptr_t ptr, uintptr_t align, size_t header_size) {
		if (!is_power_of_two(align)) {
			throw std::runtime_error("Alignment is not power of 2");
		}
		size_t modulo = ptr & (align - 1);
		size_t padding = modulo == 0 ? 0 : align - modulo;

		if (padding < header_size) {
			size_t space = header_size - padding;
			padding += (space + align - 1) / align * align;
		}
		return padding;
	}
};

#endif

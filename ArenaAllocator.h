#ifndef ARENA_ALLOCATOR
#define ARENA_ALLOCATOR

#include<cstddef>
#include<cstdint>
#include<memory>
#include<stdexcept>
#include<cstring>
#include<utility>
#include<limits>
#include<new>
#include<cassert>

class Arena_Allocator {

public:
	explicit Arena_Allocator(std::unique_ptr<std::byte[]>buffer, size_t init_len)
		: memBuf(std::move(buffer)), bufLen(memBuf ? init_len : 0), cur_offset(0), prev_offset(0) {
		buffer = nullptr;
	}

	void arena_free_all() {
		cur_offset = 0;
		prev_offset = 0;
	}

	~Arena_Allocator() = default;

	Arena_Allocator(const Arena_Allocator&) = delete;
	Arena_Allocator& operator=(const Arena_Allocator&) = delete;

	Arena_Allocator(Arena_Allocator&& a) noexcept
		: memBuf(std::move(a.memBuf)), bufLen(a.bufLen), cur_offset(a.cur_offset), prev_offset(a.prev_offset){
		a.memBuf = nullptr;
		a.bufLen = 0;
		a.cur_offset = 0;
		a.prev_offset = 0;
	}

	Arena_Allocator& operator=(Arena_Allocator&& rhs) noexcept {
		this->memBuf = std::move(rhs.memBuf);
		this->bufLen = rhs.bufLen;
		this->cur_offset = rhs.cur_offset;
		this->prev_offset = rhs.prev_offset;
		rhs.bufLen = 0;
		rhs.cur_offset = 0;
		rhs.prev_offset = 0;
		return *this;
	}

	void* arena_allocate(size_t size, size_t align) {
		uintptr_t buf = reinterpret_cast<uintptr_t>(memBuf.get());
		uintptr_t cur_ptr = buf + static_cast<uintptr_t>(cur_offset);
		uintptr_t offset = align_forward(cur_ptr, align);
		offset -= buf;

		if (offset < bufLen && size <= bufLen - offset) {
			void* ptr = &memBuf[offset];
			prev_offset = offset;
			cur_offset = offset + size;
			memset(ptr, 0, size);
			return ptr;
		}
		return nullptr;
	}

	void* arena_resize(void* old_memory, size_t old_size, size_t new_size, size_t align) {
		std::byte* old_mem = static_cast<std::byte*>(old_memory);
		if (!is_power_of_two(align)) {
			throw std::runtime_error("Alignment is not power of 2");
		}
		uintptr_t old_mem_buf = reinterpret_cast<uintptr_t>(old_mem);

		if (old_mem == nullptr || old_size == 0) {
			return arena_allocate(new_size, align);
		}
		else if (memBuf.get() <= old_mem && old_mem < memBuf.get() + cur_offset) {
			if (memBuf.get() + prev_offset == old_mem && old_size == cur_offset - prev_offset && old_mem_buf%align==0) {
				if (new_size > bufLen - prev_offset) {
					return nullptr;
				}
				if (new_size > old_size) {
					memset(&memBuf[cur_offset], 0, new_size - old_size);
				}
				cur_offset = prev_offset + new_size;
				return old_memory;
			}
			else {
				void* new_memory = arena_allocate(new_size, align);
				size_t copy_size = old_size < new_size ? old_size : new_size;
				if (new_memory == nullptr) {
					return nullptr;
				}
				memmove(new_memory, old_memory, copy_size);
				return new_memory;
			}
		}
		else {
			return nullptr;
		}
	}

	template<typename T, typename... Args>
	T* create(Args&&... args) {
		void* ptr = arena_allocate(sizeof(T), alignof(T));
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

		void* ptr = arena_allocate(sizeof(T) * size, alignof(T));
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
	std::unique_ptr<std::byte[]> memBuf{};
	size_t bufLen{};
	size_t cur_offset{};
	size_t prev_offset{}; 

	bool is_power_of_two(uintptr_t p) {
		return p!=0 && (p & (p - 1)) == 0;
	}

	uintptr_t align_forward(uintptr_t ptr, size_t align) {
		uintptr_t p{}, a{}, modulo{};
		if (!is_power_of_two(align)) {
			throw std::runtime_error("Alignment is not power of 2");
		}
		p = ptr;
		a = static_cast<uintptr_t>(align);
		modulo = p & (a - 1);
		if (modulo != 0) {
			p += a - modulo;
		}
		return p;
	}
};


#endif
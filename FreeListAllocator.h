#ifndef FREE_LIST_ALLOCATOR
#define FREE_LIST_ALLOCATOR

#include<memory>
#include<cassert>

struct Free_List_Allocation_Header {
	size_t block_size{};
	size_t padding{};
};

struct Free_List_Node {
	Free_List_Node* next{};
	size_t block_size{};
};

enum Placement_Policy {
	Placement_Policy_Find_First,
	Placement_Policy_Find_Best
};

class Free_List_Allocator {
public:
	Free_List_Allocator(std::unique_ptr<std::byte[]> buf, size_t len)
		: mem_buf(std::move(buf)), size(mem_buf ? len:0) {
		assert(mem_buf && "Buffer must not be null");
		assert(size > sizeof(Free_List_Node) && "Buffer size must be greater than Free_List_Node size");
		policy = Placement_Policy_Find_First;
		free_list_free_all();
	}

	void free_list_free_all() {
		head = reinterpret_cast<Free_List_Node*>(mem_buf.get());
		head->next = nullptr;
		head->block_size = size;
		used = 0;
	}

	~Free_List_Allocator() = default;
	Free_List_Allocator(const Free_List_Allocator&) = delete;
	Free_List_Allocator& operator=(const Free_List_Allocator&) = delete;

	Free_List_Allocator(Free_List_Allocator&& rhs) noexcept
		:mem_buf(std::move(rhs.mem_buf)), size(rhs.size), used(rhs.used), head(rhs.head), policy(rhs.policy) {
		rhs.mem_buf = nullptr;
		rhs.head = nullptr;
		rhs.used = 0;
		rhs.size = 0;
	}

	Free_List_Allocator& operator=(Free_List_Allocator&& rhs) noexcept {
		if (this == &rhs) {
			return *this;
		}
		this->mem_buf = std::move(rhs.mem_buf);
		this->size = rhs.size;
		this->used = rhs.used;
		this->head = rhs.head;
		this->policy = rhs.policy;
		rhs.mem_buf = nullptr;
		rhs.head = nullptr;
		rhs.used = 0;
		rhs.size = 0;
		return *this;
	}

	void* free_list_alloc_align(size_t size, size_t align) {
		assert(is_power_of_two(align) && "Alignment must be a power of two");
		if (align < 8) {
			align = 8;
		}
		size = (size + 7) & (~static_cast<size_t>(7));
		size_t padding = 0;
		Free_List_Node* prev_node = nullptr;
		Free_List_Node* node = nullptr;
		switch (policy) {
		case Placement_Policy_Find_First:
			node = free_list_find_first(size, align, padding, prev_node);
			break;
		case Placement_Policy_Find_Best:
			node = free_list_find_best(size, align, padding, prev_node);
			break;
		default:
			node = free_list_find_first(size, align, padding, prev_node);
		}
		if (node == nullptr) {
			return nullptr;
		}
		size_t required_size = size + padding;
		size_t remaining_size = node->block_size - required_size;

		if (remaining_size >= sizeof(Free_List_Node)) {
			Free_List_Node* new_node = reinterpret_cast<Free_List_Node*>(reinterpret_cast<uintptr_t>(node) + required_size);
			new_node->block_size = remaining_size;
			free_list_node_insert(new_node, node);
		}
		else {
			required_size = node->block_size;
		}
		free_list_node_remove(node, prev_node);
		Free_List_Allocation_Header* header = reinterpret_cast<Free_List_Allocation_Header*>(reinterpret_cast<uintptr_t>(node) + padding - sizeof(Free_List_Allocation_Header));
		header->block_size = required_size;
		header->padding = padding - sizeof(Free_List_Allocation_Header);
		used += required_size;
		return reinterpret_cast<void*>(reinterpret_cast<size_t>(header) + sizeof(Free_List_Allocation_Header));
	}

	void free_list_free(void* ptr) {
		if (ptr == nullptr) { 
			return;
		}
		Free_List_Allocation_Header* header = reinterpret_cast<Free_List_Allocation_Header*>(reinterpret_cast<uintptr_t>(ptr) - sizeof(Free_List_Allocation_Header));
		size_t block_size = header->block_size;
		Free_List_Node* free_node = reinterpret_cast<Free_List_Node*>(reinterpret_cast<uintptr_t>(header) - header->padding);
		free_node->block_size = block_size;
		free_node->next = nullptr;
		Free_List_Node* node = head;
		Free_List_Node* prev_node = nullptr;
		while (node != nullptr && node < free_node) {
			prev_node = node;
			node = node->next;
		}
		free_list_node_insert(free_node, prev_node);
		this->used -= block_size;
		free_list_coalesce(prev_node, free_node);
	}



private:
	std::unique_ptr<std::byte[]> mem_buf{};
	size_t size{};
	size_t used{};
	Free_List_Node* head;
	Placement_Policy policy;

	bool is_power_of_two(size_t x) {
		return (x != 0) && ((x & (x - 1)) == 0);
	}

	size_t calc_padding_with_header(uintptr_t ptr, size_t align, size_t header_size) {
		assert(is_power_of_two(align) && "Alignment must be a power of two");
		size_t modulo = ptr & (align - 1);
		size_t padding = modulo == 0 ? 0 : align - modulo;

		if (padding < header_size) {
			size_t space = header_size - padding;
			padding += (space + align - 1) / align * align;
		}
		return padding;
	}

	Free_List_Node* free_list_find_first(size_t size, size_t align, size_t& padding_, Free_List_Node*& prev_node_) {
		Free_List_Node* node = head;
		Free_List_Node* prev_node = nullptr;

		size_t padding = 0;
		while (node != nullptr) {
			padding = calc_padding_with_header(reinterpret_cast<uintptr_t>(node), align, sizeof(Free_List_Allocation_Header));
			size_t required_size = size + padding;
			if (node->block_size >= required_size) {
				break;
			}
			prev_node = node;
			node = node->next;
		}
		padding_ = padding;
		prev_node_ = prev_node;
		return node;
	}

	Free_List_Node* free_list_find_best(size_t size, size_t align, size_t& padding_, Free_List_Node*& prev_node_) {
		Free_List_Node* node = head;
		Free_List_Node* prev_node = nullptr;
		size_t best_fit_size = SIZE_MAX;
		Free_List_Node* best_fit_node = nullptr;
		Free_List_Node* best_fit_prev_node = nullptr;
		size_t best_fit_padding = 0;
		while (node != nullptr) {
			size_t padding = calc_padding_with_header(reinterpret_cast<uintptr_t>(node), align, sizeof(Free_List_Allocation_Header));
			size_t required_size = size + padding;
			if (node->block_size >= required_size && node->block_size - required_size < best_fit_size) {
				best_fit_size = node->block_size - required_size;
				best_fit_node = node;
				best_fit_prev_node = prev_node;
				best_fit_padding = padding;
			}
			prev_node = node;
			node = node->next;
		}
		padding_ = best_fit_padding;
		prev_node_ = best_fit_prev_node;
		return best_fit_node;
	}

	void free_list_node_insert(Free_List_Node* node, Free_List_Node* prev_node) {
		if (prev_node == nullptr) {
			node->next = head;
			head = node;
		}
		else {
			node->next = prev_node->next;
			prev_node->next = node;
		}
	}

	void free_list_node_remove(Free_List_Node* node, Free_List_Node* prev_node) {
		if (prev_node == nullptr) {
			head = node->next;
		}
		else {
			prev_node->next = node->next;
		}
	}

	void free_list_coalesce(Free_List_Node* prev_node, Free_List_Node* free_node) {
		if (free_node->next != nullptr && reinterpret_cast<uintptr_t>(free_node) + free_node->block_size == reinterpret_cast<uintptr_t>(free_node->next)) {
			free_node->block_size += free_node->next->block_size;
			free_list_node_remove(free_node->next, free_node);
		}
		if (prev_node != nullptr && reinterpret_cast<uintptr_t>(prev_node) + prev_node->block_size == reinterpret_cast<uintptr_t>(free_node)) {
			prev_node->block_size += free_node->block_size;
			free_list_node_remove(free_node, prev_node);
		}
	}
};

#endif

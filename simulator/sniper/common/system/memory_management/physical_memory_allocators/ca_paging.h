

#pragma once

#include "physical_memory_allocator.h"

class ContiguousAwareAllocator : public PhysicalMemoryAllocator
{
public:
    ContiguousAwareAllocator(String name, UInt64 memory_size, int max_order, UInt64 kernel_size, String frag_type);
    virtual ~ContiguousAwareAllocator() {};

    std::pair<UInt64, UInt64> allocate(UInt64 size, UInt64 address = 0, UInt64 core_id = -1, bool is_pagetable_allocation = false);
    std::vector<Range> allocate_ranges(IntPtr start_va, IntPtr end_va, int app_id);
    void deallocate(UInt64 address, UInt64 core_id) {};
    
    void fragment_memory();
    // Returns <physical page, page_size>
    UInt64 allocate_contiguous(UInt64 address, UInt64 vma_start, UInt64 vma_end, UInt64 core_id);

private:
    int m_memory_size;
    int m_max_order;
    int m_kernel_size;

    UInt64 m_total_pages;
    UInt64 m_free_pages;

    std::ofstream log_file;
    std::string log_file_name;

    // <start_address, final_address>
    std::vector<std::tuple<UInt64, UInt64>> contiguous_map;
    UInt64 next_fit_idx;

    // for 4KB empty page
    std::vector<std::tuple<UInt64>> small_map;

    /*
    struct sub_vma_info {
	    UInt64 start;
	    UInt64 end;
	    UInt64 offset;
    };

    struct vma_info {
	    UInt64 start;
	    UInt64 end;
	    UInt64 num_offset;
	    std::vector<sub_vma_info> sub_vma_map;
    };
    
    std::vector<vma_info> vma_map;
    */

    // <start_virtual_address, final_virtual_address, start_physical_address>
    std::vector<std::tuple<UInt64, UInt64, UInt64>> vma_map;

};

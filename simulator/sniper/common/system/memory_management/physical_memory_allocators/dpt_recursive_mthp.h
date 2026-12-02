#pragma once
#include <vector>
#include <map>
#include <bitset>

#include "dpt_buddy.h"
#include "physical_memory_allocator.h"
#include "rangelb.h"
#include <tuple>

using namespace std;

class DptRecursivemTHPAllocator : public PhysicalMemoryAllocator
{
public:
    DptRecursivemTHPAllocator(String name, int memory_size, int max_order, int kernel_size, String frag_type, float threshold_for_promotion, int mthp_size);
    ~DptRecursivemTHPAllocator();

    std::pair<UInt64, UInt64> allocate(UInt64 size, UInt64 address = 0, UInt64 core_id = -1, bool is_pagetable_allocation = false);
    std::vector<Range> allocate_ranges(IntPtr start_va, IntPtr end_va, int app_id);
    UInt64 givePageFast(UInt64 size, UInt64 address = 0, UInt64 core_id = -1);
    void deallocate(UInt64 region, UInt64 core_id);
    void fragment_memory();
    // <physical address of page, promoted?, reserved size>
    std::tuple<UInt64, bool, UInt64> checkFor2MBAllocation(UInt64 address, UInt64 core_id);
    bool demote_page();

    IntPtr isLargePageReserved(IntPtr address){
    	for (UInt64 log2_page_size = 9; log2_page_size > 0; log2_page_size--)
	{
		if (two_mb_maps[9 - log2_page_size].find(address >> (12 + log2_page_size)) 
				!= two_mb_maps[9 - log2_page_size].end())
		    return get<0>(two_mb_maps[9 - log2_page_size][address >> (12 + log2_page_size)]);
	}
        return -1;
    }

    virtual UInt64 handle_page_table_allocations(UInt64 bytes)
    {
        stats.kernel_pages_used += 1;
        UInt64 temp = kernel_start_address;
        kernel_start_address += bytes; // This function is useful mainly for the page table allocation in the HDC, HT and Elastic Cuckoo Hash Table; For Radix we can invoke the conventional allocator directly
       // std::cout << "Kernel pages allocated" << stats.kernel_pages_used << std::endl;

        return temp/4096;
    }

    virtual void handle_page_table_deallocations(UInt64 bytes)
    {
        stats.kernel_pages_used -= 1;
        kernel_start_address -= bytes;
        //std::cout << "Kernel pages after deallocation: " << stats.kernel_pages_used << std::endl;

    }

    UInt64 getFreePages() const;
    UInt64 getTotalPages() const;
    double getAverageSizeRatio();
    double getLargePageRatio();

    struct
    {
        UInt64 four_kb_allocated;
	std::array<UInt64, 9> two_mb_reserved;
	std::array<UInt64, 9> two_mb_promoted;
	std::array<UInt64, 9> two_mb_demoted;
        UInt64 total_allocations;
        UInt64 kernel_pages_used;
        UInt64 page_allocated;
        UInt64 pt_allocated_success;
        UInt64 pt_allocated_migrated;
        UInt64 pt_allocated_failed;
    } stats;

    double (DptRecursivemTHPAllocator::*frag_fun)();

    std::ofstream log_file;
    std::string log_file_name;

protected:
    DptBuddy *buddy_allocator;
    // This threshold is used to determine when to promote a 2MB region based on the 4KB page utilization
    float threshold_for_promotion;
    // number of pages in mHTP page, max mthp_size is 512
    int mthp_size;
    int log2_mthp_size;
    // This map is used to track 2MB-large regions
    // std::map<UInt64, std::tuple<UInt64, std::bitset<512>, bool>> two_mb_map; 
    // IDX	0	1	2	3	4	5	6	7	8
    // SIZE	2MB	1MB	512KB	256KB	128KB	64KB	32KB	16KB	8KB
    std::array<std::map<UInt64, std::tuple<UInt64, std::bitset<512>, bool>>, 9> two_mb_maps; // <region_2MB, <region_begin, bitset, promoted>>
    UInt64 m_frag_factor;
};

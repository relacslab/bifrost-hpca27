#include "mimicos.h"
#include "dpt_allocator.h"
#include "physical_memory_allocator.h"
#include "simulator.h"
#include "stats.h"   
#include "config.hpp"

#include <utility>
#include <cmath>
#include <iostream>
#include <fstream>
#include <list>
#include <vector>
#include <algorithm>
#include <cmath>
#include <random>
#include <tuple>
#include <cassert>

//#define DEBUG

using namespace std;

DptAllocator::DptAllocator(String name, int memory_size, int max_order, int kernel_size, String frag_type) :
	PhysicalMemoryAllocator(name, memory_size, kernel_size)

{
	log_file_name = "baseline_allocator.log";
	log_file_name = std::string(Sim()->getConfig()->getOutputDirectory().c_str()) + "/" + log_file_name;
	log_file.open(log_file_name.c_str(), ios::out | ios::app);
	
	stats.page_allocated = 0;
	stats.pt_allocated_success = 0;
	stats.pt_allocated_migrated = 0;
	stats.pt_allocated_failed = 0;

	registerStatsMetric(name, 0, "page_allocated", &stats.page_allocated);
	registerStatsMetric(name, 0, "pt_allocated_success", &stats.pt_allocated_success);
	registerStatsMetric(name, 0, "pt_allocated_migrated", &stats.pt_allocated_migrated);
	registerStatsMetric(name, 0, "pt_allocated_failed", &stats.pt_allocated_failed);
	
	int free_hp = Sim()->getCfg()->getInt("perf_model/" + m_name + "/free_huge_page");
	assert((free_hp != 0) && "free_hp must not be zero");
	buddy_allocator = new DptBuddy(memory_size, max_order, kernel_size, frag_type, 21, free_hp);
}

/**
 * @brief Allocates a block of physical memory.
 *
 * This function allocates a block of physical memory of the specified size.
 *
 * @param bytes The number of bytes to allocate.
 * @param address The address hint for the allocation.
 * @param core_id The ID of the core requesting the allocation.
 * @param is_pagetable_allocation A flag indicating if the allocation is for a page table.
 * @return The physical address of the allocated memory block.
 */
std::pair<UInt64,UInt64> DptAllocator::allocate(UInt64 bytes, UInt64 address, UInt64 core_id, bool is_pagetable_allocation)
{
#ifdef DEBUG
	log_file << "DptAllocator::allocate(" << bytes << ", " << address << ", " << core_id << ", " << is_pagetable_allocation << ")" << endl;
#endif
	// If the allocation is for a page table, handle it separately
	if (is_pagetable_allocation)
	{
		// TODO[DPT] : allocate page table
		auto allocation_result = buddy_allocator->pt_allocate(4096, address, core_id);
		UInt64 physical_page = std::get<0>(allocation_result);

		if (std::get<1>(allocation_result) == 0) {
			stats.pt_allocated_success++;
		}
		else if (std::get<1>(allocation_result) == 1) {
			stats.pt_allocated_migrated++;
			
			// migrate address
			auto migrate_address = std::get<2>(allocation_result);
			auto migrate_ppn = std::get<3>(allocation_result); 
			Sim()->getMimicOS()->getPageTable(core_id)->deletePage(migrate_address);
			Sim()->getMimicOS()->getPageTable(core_id)->updatePageTableFrames(migrate_address, core_id, migrate_ppn, 12, std::vector<UInt64> {});
		}
		else if (std::get<1>(allocation_result) == 2) {
			stats.pt_allocated_failed++;
		}
		
		/*
		UInt64 physical_page = buddy_allocator->allocate(bytes, address, core_id);
		stats.pt_allocated_success++;
		*/

		return make_pair(physical_page, 12); // Return the physical address and the page size
	}
	else
	{
		// Simply allocate the memory block using the buddy allocator
		UInt64 physical_page = buddy_allocator->allocate(bytes, address, core_id);
		stats.page_allocated++;

		return make_pair(physical_page, 12); // Return the physical address and the page size
	}
}


UInt64 DptAllocator::givePageFast(UInt64 bytes, UInt64 address, UInt64 core_id)
{
	// Just for the sake of testing the buddy allocator
	UInt64 physical_page = buddy_allocator->allocate(bytes, address, core_id);
	return physical_page;
}

void DptAllocator::deallocate(UInt64 region_begin, UInt64 core_id)
{
}

std::vector<Range> DptAllocator::allocate_ranges(IntPtr start_va, IntPtr end_va, int app_id)
{
	// Not implemented - just return an empty vector
	std::vector<Range> ranges;
	return ranges;
}

void DptAllocator::fragment_memory()
{
	double target_fragmentation = Sim()->getCfg()->getFloat("perf_model/" + m_name + "/target_fragmentation");
	int free_hp = Sim()->getCfg()->getFloat("perf_model/" + m_name + "/free_huge_page");
	buddy_allocator->fragmentMemory(target_fragmentation, free_hp);
	return;
}




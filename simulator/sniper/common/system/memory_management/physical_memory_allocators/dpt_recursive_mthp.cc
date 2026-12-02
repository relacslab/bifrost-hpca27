#include "mimicos.h"
#include "dpt_recursive_mthp.h"
#include "physical_memory_allocator.h"
#include "stats.h"
#include "simulator.h"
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
#include <bitset>

// #define DEBUG_RESERVATION_THP (1)

// TODO[ABC_mTHP] : ADD NEW FILE
using namespace std;

/*
 * DptRecursivemTHPAllocator is a specialized allocator that tries to reserve 2MB pages 
 * whenever possible (i.e., for Transparent Huge Pages or THP). If 2MB reservations fail, 
 * it falls back to a buddy allocator for 4KB pages. This approach allows mixing large pages 
// TODO[ABC_mTHP] : ADD NEW FILE
 * (2MB) for contiguous memory when utilization is high enough, and smaller 4KB pages otherwise.
 *
 * Key data structures:
 *   - two_mb_map: Maps a 2MB-region index (region_2MB) to a tuple of:
 *       (1) The starting physical address of that 2MB region,
 *       (2) A bitset<512> representing which 4KB pages within the 2MB region are in use,
 *       (3) A bool flag indicating whether the region has been promoted (fully used as a 2MB page).
 *   - buddy_allocator: A fallback buddy allocator for normal 4KB allocations and for reserving 
 *                      contiguous 2MB blocks when possible.
 *
 * Statistics tracked include:
 *   - four_kb_allocated
 *   - two_mb_reserved
 *   - two_mb_promoted
 *   - two_mb_demoted
 *   - total_allocations
 *   - kernel_pages_used
 *
 * threshold_for_promotion sets the fraction of used 4KB pages in a 2MB region needed to "promote"
 * the entire region to a single 2MB large page mapping.
 */
DptRecursivemTHPAllocator::DptRecursivemTHPAllocator(String name,
                                                 int memory_size,
                                                 int max_order,
                                                 int kernel_size,
                                                 String frag_type,
                                                 float _threshold_for_promotion,
						 int mthp_size)
   : PhysicalMemoryAllocator(name, memory_size, kernel_size),
     threshold_for_promotion(_threshold_for_promotion),
     mthp_size(mthp_size)
{
	log_file_name = "reservation_mthp.log";
	log_file_name = std::string(Sim()->getConfig()->getOutputDirectory().c_str()) + "/"+ log_file_name;
	log_file.open(log_file_name);

	log_file << "[MimicOS] Creating Reservation-based THP Allocator" << std::endl;

	// Initialize the stats counters
	stats.four_kb_allocated = 0;
	stats.total_allocations = 0;
	stats.kernel_pages_used = 0;
	stats.page_allocated = 0;
	stats.pt_allocated_success = 0;
	stats.pt_allocated_migrated = 0;
	stats.pt_allocated_failed = 0;

	for (int i = 0; i < 9; i++) {
		stats.two_mb_reserved[i] = 0;
		stats.two_mb_promoted[i] = 0;
		stats.two_mb_demoted[i]  = 0;
	}

	int free_hp = Sim()->getCfg()->getInt("perf_model/" + m_name + "/free_huge_page");
	assert((free_hp != 0) && "free_hp must not be zero");
	// Create a buddy allocator for fallback memory requests
	buddy_allocator = new DptBuddy(memory_size, max_order, kernel_size, frag_type, mthp_size, free_hp);

	// Register stats metrics
	registerStatsMetric(name, 0, "four_kb_allocated", &stats.four_kb_allocated);
	registerStatsMetric(name, 0, "total_allocations", &stats.total_allocations);
	registerStatsMetric(name, 0, "kernel_pages_used", &stats.kernel_pages_used);
	registerStatsMetric(name, 0, "page_allocated", &stats.page_allocated);
	registerStatsMetric(name, 0, "pt_allocated_success", &stats.pt_allocated_success);
	registerStatsMetric(name, 0, "pt_allocated_migrated", &stats.pt_allocated_migrated);
	registerStatsMetric(name, 0, "pt_allocated_failed", &stats.pt_allocated_failed);

	for (UInt64 i = 0; i < 9; i++) 
	{
		String reserved_name = String("two_mb_reserved_") + String(std::to_string(i).c_str());
		String promoted_name = String("two_mb_promoted_") + String(std::to_string(i).c_str());
		String demoted_name = String("two_mb_demoted_") + String(std::to_string(i).c_str());

		registerStatsMetric(name, 0, reserved_name, &stats.two_mb_reserved[i]);
		registerStatsMetric(name, 0, promoted_name, &stats.two_mb_promoted[i]);
		registerStatsMetric(name, 0, demoted_name, &stats.two_mb_demoted[i]);
	}
}

DptRecursivemTHPAllocator::~DptRecursivemTHPAllocator()
{
	delete buddy_allocator;
}

/*
 * demote_page():
 *   - Searches through all allocated 2MB regions in two_mb_map to find the one with the
 *     lowest utilization (least allocated 4KB pages). That region is then "demoted" by 
 *     freeing its unused pages, removing the region from two_mb_map, and letting the 
 *     buddy allocator take back the partially unused space.
 *   - This can free up memory for new allocations. Typically used when no large or small
 *     allocations can succeed, so we demote a region to reclaim partial space.
 *
 * Returns 'true' if a demotion occurred, or 'false' if there are no demotable 2MB regions.
 */
bool DptRecursivemTHPAllocator::demote_page()
{
	// We'll collect <2MB_index, utilization> pairs and sort them by ascending utilization
	std::vector<std::pair<UInt64, double>> utilization;

#ifdef DEBUG_RESERVATION_THP
	log_file << "Debug: Starting to sort region_2MB based on utilization" << std::endl;
#endif

	UInt64 page_size;
	UInt64 log2_page_size;
	for (log2_page_size = 1; log2_page_size < 10; log2_page_size++) 
	{
		page_size = 1 << log2_page_size;
		for (auto it = two_mb_maps[9 - log2_page_size].begin(); it != two_mb_maps[9 - log2_page_size].end(); it++)
		{
			// Skip any regions already "promoted" (fully used or mapped at 2MB)
			if (std::get<2>(it->second))
				continue;

			double util = static_cast<double>(std::get<1>(it->second).count()) / page_size;
			utilization.push_back(std::make_pair(it->first, util));
		}

		if (utilization.size() != 0)
			break;
	}

	// Sort by ascending utilization
	std::sort(utilization.begin(), utilization.end(),
	          [](std::pair<UInt64, double> &left, std::pair<UInt64, double> &right)
	          { return left.second < right.second; });

#ifdef DEBUG_RESERVATION_THP
	log_file << "Debug: Sorted utilization vector" << std::endl;
#endif

	// If there's no 2MB region to demote, return false
	if (utilization.size() == 0)
	{
#ifdef DEBUG_RESERVATION_THP
		log_file << "Debug: No regions to demote, returning false" << std::endl;
#endif
		return false;
	}

	// Take the region with the lowest utilization
	UInt64 region_2MB = utilization[0].first;
	UInt64 region_begin = std::get<0>(two_mb_maps[9 - log2_page_size][region_2MB]);
	UInt64 region_size  = page_size; // 512 pages of 4KB each => 2MB total
	UInt64 chunk        = region_size;

#ifdef DEBUG_RESERVATION_THP
	log_file << "Debug: Removing region_2MB with utilization: " << utilization[0].second << std::endl;
#endif

	// For each 4KB sub-page not in use (bit is not set), free it in the buddy allocator
	for (UInt64 j = 0; j < chunk; j++)
	{
		if (std::get<1>(two_mb_maps[9 - log2_page_size][region_2MB])[j])
			continue;

		buddy_allocator->free(region_begin + j, region_begin + (j + 1));
	}

#ifdef DEBUG_RESERVATION_THP
	log_file << "Demoted 2MB region with utilization: " << utilization[0].second
	         << " and freed " << 512 - std::get<1>(two_mb_maps[9 - log2_page_size][region_2MB]).count() << " pages" << std::endl;
#endif

	stats.two_mb_demoted[9 - log2_page_size]++;

	// Remove this region from the map entirely
	two_mb_maps[9 - log2_page_size].erase(utilization[0].first);

#ifdef DEBUG_RESERVATION_THP
	log_file << "Debug: Updated stats and erased region_2MB from two_mb_map" << std::endl;
#endif

	return true;
}

// (physical address of page, promoted, page_size) 
std::tuple<UInt64, bool, UInt64> DptRecursivemTHPAllocator::checkFor2MBAllocation(UInt64 address, UInt64 core_id)
{
	for (UInt64 log2_page_size = 9; log2_page_size > 0; log2_page_size--) {
		UInt64 region_2MB = address >> (12 + log2_page_size);           
	
		if (two_mb_maps[9 - log2_page_size].find(region_2MB) == two_mb_maps[9 - log2_page_size].end())
		{
			// TODO[OSM] : Implementation reserve_page
			auto two_mb_reserved_region = buddy_allocator->reserve_page(address, core_id, log2_page_size);
			if (std::get<0>(two_mb_reserved_region) == static_cast<UInt64>(-1))
			{
				continue;
			}
			else
			{
#ifdef DEBUG_RESERVATION_THP
				log_file << "Debug: Reserve at size: " << log2_page_size << std::endl;
				log_file << "Debug: Reserve at region: " << region_2MB << std::endl;
#endif
				two_mb_maps[9 - log2_page_size][region_2MB] = std::make_tuple(std::get<0>(two_mb_reserved_region),
									 std::bitset<512>(), 
									 false /* not promoted*/ );
				stats.two_mb_reserved[9 - log2_page_size]++;
			}
		}

		auto &region = two_mb_maps[9 - log2_page_size][region_2MB];
	
		if (std::get<2>(region))
		{
#ifdef DEBUG_RESERVATION_THP
			log_file << "Debug: Error at size: " << log2_page_size << std::endl;
			log_file << "Debug: Error at region: " << region_2MB << std::endl;
			log_file << "Debug: Error at address: " << address << std::endl;
#endif
			// TODO[Bifrost]
			// assert(false);
			return std::make_tuple((UInt64)-1, false, 0);
		}
		else
		{
			auto &bitset = std::get<1>(region);
			int offset_in_2MB = (address >> 12) & ((1 << log2_page_size) - 1);  // local re-calc

			bitset.set(offset_in_2MB);

			UInt64 page_size = 1 << log2_page_size;
			float utilization = static_cast<float>(bitset.count()) / page_size;

			bool ready_to_promote = (utilization >= threshold_for_promotion);
#ifdef DEBUG_RESERVATION_THP
			log_file << "Debug: Check size: " << log2_page_size << std::endl;
#endif
			if (ready_to_promote && !std::get<2>(region))
			{
				std::get<2>(region) = true;  // Mark as promoted
				stats.two_mb_promoted[9 - log2_page_size]++;

#ifdef DEBUG_RESERVATION_THP
				log_file << "Debug: Promote at size: " << log2_page_size << std::endl;
				log_file << "Debug: Promote at region: " << region_2MB << std::endl;
#endif
				return std::make_tuple(std::get<0>(region), true, log2_page_size);
			}
			else
			{
				return std::make_tuple(std::get<0>(region) + offset_in_2MB, false, log2_page_size);
			}
		}
	}

	// Should not reach here
	return std::make_tuple((UInt64)-1, false, 0);
}

/*
 * allocate(...):
 *   - This is the main entry point for user-level (non-pagetable) allocations.
 *   - If is_pagetable_allocation == true, we pass it on to the buddy allocator 
 *     because page tables are always 4KB in this model.
 *   - Otherwise, we check if we can place the address in a 2MB region via checkFor2MBAllocation(...).
 *     * If that returns a valid address, we use it. Possibly at 21 bits if "promoted," or 12 bits 
 *       if not.
 *     * If 2MB fails, we fallback to the buddy allocator for a 4KB allocation.
 *       - If the buddy also fails, we try demote_page() to free partial 2MB regions, 
 *         and then retry. 
 *
 * Returns:
 *   ( physical_address , page_size_in_bits ) or ( -1 , 12 ) if no memory is available.
 */
std::pair<UInt64, UInt64> DptRecursivemTHPAllocator::allocate(UInt64 size, UInt64 address, UInt64 core_id, bool is_pagetable_allocation)
{
	stats.total_allocations++;
#ifdef DEBUG_RESERVATION_THP
	log_file << "DptRecursivemTHPAllocator::allocate(" << size << ", " << address << ", " << core_id << ")" << std::endl;
#endif

	// Page table allocations always go to the buddy allocator in 4KB form
	if (is_pagetable_allocation)
	{
		// auto page = buddy_allocator->allocate(size, address, core_id);
		// stats.pt_allocated_success++;
		
		auto allocation_result = buddy_allocator->pt_allocate(size, address, core_id);
		UInt64 page = std::get<0>(allocation_result);
		if (std::get<1>(allocation_result) == 0)
			stats.pt_allocated_success++;
		else if (std::get<1>(allocation_result) == 1) 
		{
			stats.pt_allocated_migrated++;

			// migrate address
			auto migrate_address = std::get<2>(allocation_result);
			auto migrate_ppn = std::get<3>(allocation_result);
			Sim()->getMimicOS()->getPageTable(core_id)->deletePage(migrate_address);
			Sim()->getMimicOS()->getPageTable(core_id)->updatePageTableFrames(migrate_address, core_id, migrate_ppn, 12, std::vector<UInt64> {});
		}
		else if (std::get<1>(allocation_result) == 2)
			stats.pt_allocated_failed++;

#ifdef DEBUG_RESERVATION_THP
		log_file << "Debug: Pagetable allocation, result = " << page << std::endl;
#endif
		stats.four_kb_allocated++;
		if (size == 4096)
			return make_pair(page, 12);
		if (size == 8192)
			return make_pair(page, 12);
		if (size == 16384)
			return make_pair(page, 12);
		return make_pair(page, 12);
	}

	// Attempt to allocate within a 2MB chunk
	auto page_2mb_result = checkFor2MBAllocation(address, core_id);

#ifdef DEBUG_RESERVATION_THP
	log_file << "Debug: Checked for 2MB allocation, result = " << get<0>(page_2mb_result) << std::endl;
#endif

	// If we got a valid address, we either just reserved or used an existing 2MB region
	if (std::get<0>(page_2mb_result) != static_cast<UInt64>(-1))
	{
#ifdef DEBUG_RESERVATION_THP
		log_file << "Debug: There is a 2MB allocation (either promoted now or reserved now), returning physical address" << std::endl;
#endif
		if (std::get<1>(page_2mb_result))
		{
			// The page got promoted to 2MB
#ifdef DEBUG_RESERVATION_THP
			log_file << "Debug: The page just got promoted, returning physical address with 2MB flag" << std::endl;
#endif
			return make_pair(std::get<0>(page_2mb_result), 12 + std::get<2>(page_2mb_result));
		}
		else
		{
			// We remain in 4KB mode inside that 2MB region
#ifdef DEBUG_RESERVATION_THP
			log_file << "Debug: The page is not promoted, returning physical address with 4KB flag" << std::endl;
#endif
			return make_pair(std::get<0>(page_2mb_result), 12);
		}
	}
	else
	{
		// 2MB allocation did not succeed; fallback to buddy
#ifdef DEBUG_RESERVATION_THP
		log_file << "Debug: No 2MB allocation, falling back to buddy allocator" << std::endl;
#endif
		auto page_fallback = buddy_allocator->allocate(size, address, core_id);

		// If buddy works, we get a 4KB allocation
		if (page_fallback != static_cast<UInt64>(-1))
		{
#ifdef DEBUG_RESERVATION_THP
			log_file << "Debug: Buddy allocator succeeded, returning physical address with 4KB flag" << std::endl;
#endif
			stats.four_kb_allocated++;
			return make_pair(page_fallback, 12);
		}
		else
		{
			// If buddy fails, try demoting a partially used 2MB region
#ifdef DEBUG_RESERVATION_THP
			log_file << "Debug: Buddy allocator failed, attempting to demote a page" << std::endl;
#endif
			bool demoted = demote_page();
			if (demoted)
			{
				stats.four_kb_allocated++;
				auto page_fallback = buddy_allocator->allocate(size, address, core_id);
				return make_pair(page_fallback, 12);
			}
			else
			{
				assert(false);
				// No pages left to demote => out of memory
				return make_pair((UInt64)-1, 12);
			}
		}
	}
}

/*
 * givePageFast(...) => If we don't need the THP approach, we do a direct buddy allocation.
 */
UInt64 DptRecursivemTHPAllocator::givePageFast(UInt64 bytes, UInt64 address, UInt64 core_id)
{
#ifdef DEBUG_RESERVATION_THP
	log_file << "DptRecursivemTHPAllocator::givePageFast(" << bytes << ", " << address << ", " << core_id << ")" << std::endl;
#endif
	return buddy_allocator->allocate(bytes, address, core_id);
}

/*
 * deallocate(...) => Not implemented. Could free 4KB or 2MB pages from the relevant structures.
 */
void DptRecursivemTHPAllocator::deallocate(UInt64 region_begin, UInt64 core_id)
{
	/* Requires implementation */
	// TODO[Bifrost]
	buddy_allocator->free(region_begin, region_begin + 1);
}

/*
 * allocate_ranges(...) => Not used in this model. Could be extended if needed.
 */
std::vector<Range> DptRecursivemTHPAllocator::allocate_ranges(IntPtr start_va, IntPtr end_va, int app_id)
{
	std::vector<Range> ranges;
	return ranges;
}

/*
 * Stats / Info pass-throughs. Provide info about free pages, total pages, large page ratio, etc.
 */
UInt64 DptRecursivemTHPAllocator::getFreePages() const
{
	return buddy_allocator->getFreePages();
}

UInt64 DptRecursivemTHPAllocator::getTotalPages() const
{
	return buddy_allocator->getTotalPages();
}

double DptRecursivemTHPAllocator::getLargePageRatio()
{
	return buddy_allocator->getLargePageRatio();
}

double DptRecursivemTHPAllocator::getAverageSizeRatio()
{
	return buddy_allocator->getAverageSizeRatio();
}

/*
 * fragment_memory(...) => forcibly fragment memory in the buddy allocator, used for testing.
 */
void DptRecursivemTHPAllocator::fragment_memory()
{
	int free_hp = Sim()->getCfg()->getInt("perf_model/" + m_name + "/free_huge_page");
	double target_fragmentation = Sim()->getCfg()->getFloat("perf_model/" + m_name + "/target_fragmentation");
	buddy_allocator->fragmentMemory(target_fragmentation, free_hp);
	return;
}

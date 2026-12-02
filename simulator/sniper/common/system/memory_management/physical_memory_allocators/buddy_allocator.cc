#include "buddy_allocator.h"
#include "fixed_types.h"
#include <vector>
#include <tuple>
#include <string>
#include <iostream>
#include <cmath>
#include <random>
#include <cassert>
#include <algorithm>


// #define DEBUG_BUDDY 


using namespace std;

// TODO[ABC_mTHP] : store mTHP size
Buddy::Buddy(int memory_size, int max_order, int kernel_size, String frag_type, int mthp_size) :
m_memory_size(memory_size),  m_max_order(max_order), m_kernel_size(kernel_size),  m_frag_type(frag_type), mthp_size(mthp_size), log2_mthp_size(log2(mthp_size))

{
	log_file_name = "buddy.log";
	log_file.open(log_file_name);

#ifdef DEBUG_BUDDY
	log_file << "------ [Buddy] Initializing free lists ------" << std::endl;
	log_file << std::endl;
#endif

	for (int i = 0; i < m_max_order + 1; i++)
	{
		std::vector<std::tuple<UInt64, UInt64, bool, UInt64>> vec; // Block start, Block end
		free_list.push_back(vec);
	}
	// Set the fragmentation function based on the frag_type
	if (frag_type == "contiguity")
	{
		frag_fun = &Buddy::getAverageSizeRatio;
	}
	else if (frag_type == "largepage")
	{
		frag_fun = &Buddy::getLargePageRatio;
	}
	else
	{ // default is getLargePageRatio
		frag_fun = &Buddy::getLargePageRatio;
	}

	std::cout << "[Buddy] Memory Size: " << m_memory_size << std::endl;
	std::cout << "[Buddy] Maxorder: " << max_order << std::endl;

	UInt64 pages_in_block = static_cast<UInt64>(pow(2, m_max_order)); // start with max

	UInt64 current_order = m_max_order;

	// Initialize the free list with all the pages in memory
	// We need to subtract the kernel size from the total memory size
	UInt64 total_mem_in_pages = m_memory_size * 1024 / 4 - m_kernel_size * 1024 / 4;

	m_total_pages = total_mem_in_pages;
	m_free_pages = m_total_pages;
	
	for(int i = 0; i < 10; i++) {
		m_rsuper_pages[i] = total_mem_in_pages;
	}

	UInt64 available_mem_in_pages = total_mem_in_pages;

	UInt64 current_free = m_kernel_size * 1024 / 4;

	std::cout << "[Buddy] 4KB pages in memory: " << total_mem_in_pages << std::endl;
	std::cout << "[Buddy] 2MB pages in memory: " << total_mem_in_pages / 512 << std::endl;
	std::cout << "[Buddy] 1GB pages in memory: " << total_mem_in_pages / 512 / 512 << std::endl;

	// Initialize the free list with all the pages in memory
	while (current_free < static_cast<UInt64>(m_memory_size * 1024 / 4))
	{
		while (available_mem_in_pages >= pages_in_block)
		{
#ifdef DEBUG_BUDDY
			log_file << "[Buddy] Adding block of size " << pages_in_block << " at address " << current_free << std::endl; 
#endif
			free_list[current_order].push_back(std::make_tuple(current_free, current_free + pages_in_block - 1, false, -1));
			current_free += pages_in_block;
			available_mem_in_pages -= pages_in_block;
		}
#ifdef DEBUG_BUDDY_BUDDY_SIMPLE_THP
		log_file << "[Buddy] Order " << current_order << " has " << free_list[current_order].size() << " blocks" << std::endl;
#endif
		current_order--;
		pages_in_block = static_cast<UInt64>(pow(2, current_order));
	}
#ifdef DEBUG_BUDDY
	log_file << "[Buddy] Initialization done" << std::endl;
#endif
}

/**
 * @brief Fragment the memory to achieve a target fragmentation level.
 *
 * @param target_fragmentation The desired level of memory fragmentation.
 *
 * The function uses a random number generator with a fixed seed to ensure
 * reproducibility. It iterates through the free list of pages, starting
 * from the largest pages, and demotes them to smaller pages by splitting
 * them into smaller chunks. The process continues until the current
 * fragmentation level is less than or equal to the target fragmentation level.
 *
 * Debug information is logged if DEBUG_BUDDY is defined.
 */

// TODO [OSM] : FOR RECURSIVE MTHP
void Buddy::fragmentMemory(double target_fragmentation, int free_hp)
{
	// TODO[ABC_mTHP] : Make fragmentation in supepage
	std::cout << "[BUDDY] Fragmenting memory to achieve FMFI: " << target_fragmentation << std::endl;
	std::cout << "[BUDDY] MTHP SIZE: " << log2_mthp_size << std::endl;

	// Set free huge page
	std::cout << "Set free huge page: " << free_hp << std::endl;
	UInt64 tmp_total_pages = m_total_pages;
	if (free_hp) {
		for (auto list_it = free_list.end(); list_it != free_list.begin(); )
		{
			--list_it;
			int log2_size;

			for (auto block_it = list_it->begin(); block_it != list_it->end(); )
			{
				UInt64 start = get<0>(*block_it);
				UInt64 end = get<1>(*block_it);
				UInt64 size = end - start + 1;
				log2_size = ceil(log2(size));

				if (log2_size != 9)
					break;

				if (m_rsuper_pages[log2_size] <= free_hp * 512)
					break;
			
				UInt64 random_order = 0; 
				UInt64 chunk = size / std::pow(2, random_order);
				UInt64 pages_in_block = pow(2, random_order);
				
				for (UInt64 j = 0; j < chunk; j++)
					free_list[random_order].push_back(std::make_tuple(start + j * pages_in_block, start + (j + 1) * pages_in_block - 1, false, -1));
			
				for (UInt64 now_size = log2_size; now_size > random_order; now_size--)
					m_rsuper_pages[now_size] = m_rsuper_pages[now_size] - pow(2, log2_size);

				tmp_total_pages = tmp_total_pages - pow(2, log2_size);
				block_it = list_it->erase(block_it);
			}
				
			if (log2_size != 9)
				break;
				
			if (m_rsuper_pages[log2_size] <= free_hp * 512)
				break;
		}
	}
	
	// Init target fragmentation
	double tmp_current_fragmentation[10]; 
	double tmp_target_fragmentation[10];
	
	// Init current_frag
	// 1) consider fmfi
	bool check_fmfi = true;
	if (target_fragmentation < 0) {
		check_fmfi = false;
		target_fragmentation = -target_fragmentation;
	}
	double allocation_ratio = 1 - pow((1 - target_fragmentation), 1.0 / 512.0);
	std::cout << "[BUDDY] allocation ratio: " << allocation_ratio << std::endl;
	std::cout << "[BUDDY] tmp_total_pages: " << tmp_total_pages << std::endl;
	for (int i = 0; i < 10; i++)
		tmp_current_fragmentation[i] = 1;

	// For realistic fragmentation
	tmp_target_fragmentation[9] = pow((1-allocation_ratio), 512);
	tmp_target_fragmentation[8] = pow((1-allocation_ratio), 256);
	tmp_target_fragmentation[7] = pow((1-allocation_ratio), 128);
	tmp_target_fragmentation[6] = pow((1-allocation_ratio), 64);
	tmp_target_fragmentation[5] = pow((1-allocation_ratio), 32);
	tmp_target_fragmentation[4] = pow((1-allocation_ratio), 16);
	tmp_target_fragmentation[3] = pow((1-allocation_ratio), 8);
	tmp_target_fragmentation[2] = pow((1-allocation_ratio), 4);
	tmp_target_fragmentation[1] = pow((1-allocation_ratio), 2);
	tmp_target_fragmentation[0] = 1;
	
	std::cout << "Fragmentation End" << std::endl;
	for(int i = 0; i < 10; i++)
	{
		std::cout << "[BUDDY] Target[" << i << "]: " << tmp_target_fragmentation[i] << std::endl;
		std::cout << "[BUDDY] Current[" << i << "]: " << tmp_current_fragmentation[i] << std::endl;
	}

	// 2) Consider SUPERPAGE 
	if (check_fmfi) {
		// 64KB
		if (log2_mthp_size == 4) {
			// 64KB - 2MB : NOT USE
			for (int i = 5; i < 10; i++)
				tmp_target_fragmentation[i] = 0;

			// 16KB - 64KB : ONLY 64KB 
			// for (int i = 1; i < 5; i++)
			for (int i = 1; i < 5; i++)
				tmp_target_fragmentation[i] = tmp_target_fragmentation[4];

			// 4KB - 8KB : ONLY 8KB 
			/* */
			// for (int i = 0; i < 2; i++)
			//	tmp_target_fragmentation[i] = 1;
		}
		
		// 16KB
		if (log2_mthp_size == 2) {
			// 32KB - 2MB : NOT USE
			for (int i = 3; i < 10; i++)
				tmp_target_fragmentation[i] = 0;
			// 4KB - 16KB : ONLY 16KB 
			for (int i = 1; i < 3; i++)
				tmp_target_fragmentation[i] = 1.00; // tmp_target_fragmentation[2];
				// tmp_target_fragmentation[i] = 1.00;
		}

		/*
		// NOT 512KB than not use huge page 
		if (log2_mthp_size != 9)
			tmp_target_fragmentation[9] = 0;

		// 256KB
		if (log2_mthp_size == 6) {
			for (int i = 7; i < 10; i++)
				tmp_target_fragmentation[i] = 0;
		}

		// 64KB
		if (log2_mthp_size == 4) {
			// 64KB - 2MB : NOT USE
			for (int i = 5; i < 10; i++)
				tmp_target_fragmentation[i] = 0;
			// 4KB - 64KB : ONLY 16KB 
			for (int i = 1; i < 5; i++)
				tmp_target_fragmentation[i] = tmp_target_fragmentation[4];
		}

		// 16KB
		if (log2_mthp_size == 2) {
			// 32KB - 2MB : NOT USE
			for (int i = 3; i < 10; i++)
				tmp_target_fragmentation[i] = 0;
			// 4KB - 16KB : ONLY 16KB 
			for (int i = 1; i < 3; i++)
				tmp_target_fragmentation[i] = tmp_target_fragmentation[2];
				// tmp_target_fragmentation[i] = 1.00;
		}

		// 8KB + 64KB
		if (log2_mthp_size == 1) {
			// 128KB - 2MB : NOT USE
			for (int i = 5; i < 10; i++)
				tmp_target_fragmentation[i] = 0;
			// 16KB - 64KB : ONLY 64KB
			for (int i = 2; i < 5; i++)
				tmp_target_fragmentation[i] = tmp_target_fragmentation[4];
			// 4KB - 8KB : ONLY 8KB
			for (int i = 1; i < 2; i++)
				tmp_target_fragmentation[i] = tmp_target_fragmentation[2];
				// tmp_target_fragmentation[i] = 1.00;
		}

		// 4KB
		if (log2_mthp_size == 0) {
			for (int i = 1; i < 10; i++)
				tmp_target_fragmentation[i] = 0.00;
		}
		*/
		
		for (int i = log2_mthp_size + 1; i < 10; i++)
			tmp_target_fragmentation[i] = 0.00;
	}
	
	std::cout << "Fragmentation End" << std::endl;
	for(int i = 0; i < 10; i++)
	{
		std::cout << "[BUDDY] Target[" << i << "]: " << tmp_target_fragmentation[i] << std::endl;
		std::cout << "[BUDDY] Current[" << i << "]: " << tmp_current_fragmentation[i] << std::endl;
	}

	for (auto list_it = free_list.end(); list_it != free_list.begin(); )
	{
		--list_it;
		for (auto block_it = list_it->begin(); block_it != list_it->end(); )
		{
			UInt64 start = get<0>(*block_it);
			UInt64 end = get<1>(*block_it);
			UInt64 size = end - start + 1;

			int log2_size = ceil(log2(size));
			if (log2_size > 9) 
				break;

			UInt64 random_order = 0; 
			for (int i = 1; i < log2_size + 1; i++)
			{
				if (tmp_target_fragmentation[i] < tmp_current_fragmentation[i]) {
					random_order = i - 1;
					break;
				}
			}

			if ((random_order == 0) & (tmp_target_fragmentation[9] != 0) & (tmp_target_fragmentation[9] >= tmp_current_fragmentation[9]))
				random_order = 9;

			if (tmp_target_fragmentation[random_order] == 0)
				random_order = 0;

			// Brake Chunk
			if (random_order == log2_size)
			{
				break;
			}
			else 
			{
				UInt64 chunk = size / std::pow(2, random_order);
				UInt64 pages_in_block = pow(2, random_order);
				
				for (UInt64 j = 0; j < chunk; j++)
				{
					free_list[random_order].push_back(std::make_tuple(start + j * pages_in_block, start + (j + 1) * pages_in_block - 1, false, -1));
				}
				block_it = list_it->erase(block_it);
			}

			// Update Counter
			for (int now_size = log2_size; now_size > random_order; now_size--)
			{
				m_rsuper_pages[now_size] = m_rsuper_pages[now_size] - pow(2, log2_size);
				tmp_current_fragmentation[now_size] = (double)m_rsuper_pages[now_size] / tmp_total_pages;
			}
		}
		bool stop = true;
		for(int i = 1; i < 10; i++)
		{
			if (tmp_target_fragmentation[i] < tmp_current_fragmentation[i])
				stop = false;
		}
		if (stop)
			break;
	}
	std::cout << "Fragmentation End" << std::endl;
	for(int i = 0; i < 10; i++)
	{
		std::cout << "[BUDDY] Target[" << i << "]: " << tmp_target_fragmentation[i] << std::endl;
		std::cout << "[BUDDY] Current[" << i << "]: " << tmp_current_fragmentation[i] << std::endl;
	}

	for(int i = 0; i < 10; i++)
	{
		std::cout << "free_list size[" << i << "]: " << free_list[i].size() << std::endl;
	}


	double tmp = getLargePageRatio();
	std::cout << "[BUDDY] Initialized memory with final fragmentation: " << tmp << std::endl;
	std::cout << "[BUDDY] Free pages: " << m_free_pages << std::endl;
	std::cout << "[BUDDY] Free pages in (MB): " << m_free_pages * 4 / 1024 << std::endl;
	return;
}

/**
 * @brief TODO[Bifrost] : Fragment the memory with holes (fragment_with_hole option).
 *
 * @param target_fragmentation FMFI. The ratio of the 2MB regions that are fragmented by holes.
 * @param free_hp The number of the free huge pages (same as fragmentMemory).
 * @param num_hole The number of the holes (free 4KB pages that cut the contiguity) in each fragmented 2MB region.
 *
 * 1) Free page : Set the free huge pages in the same way as fragmentMemory.
 * 2) FMFI      : Divide the 2MB regions into the intact 2MB regions and the fragmented 2MB regions.
 * 3) Hole      : Choose num_hole random pages in each fragmented 2MB region and use them as free 4KB pages.
 *                The holes cut the contiguity: the free pages between the holes are split into the aligned blocks
 *                (the maximum size is the mTHP size) and each hole is an order 0 block.
 *                The intact 2MB regions are also split into the blocks of the maximum mTHP size.
 *
 * A fixed seed is used so that the same fragmentation is made in every run.
 */
void Buddy::fragmentMemoryWithHole(double target_fragmentation, int free_hp, int num_hole)
{
	std::cout << "[BUDDY] Fragmenting memory with hole to achieve FMFI: " << target_fragmentation << std::endl;
	std::cout << "[BUDDY] MTHP SIZE: " << log2_mthp_size << std::endl;
	std::cout << "[BUDDY] Number of holes in the fragmented 2MB region: " << num_hole << std::endl;

	// 1) Free page : Set free huge page (same as fragmentMemory)
	std::cout << "Set free huge page: " << free_hp << std::endl;
	UInt64 tmp_total_pages = m_total_pages;
	if (free_hp) {
		for (auto list_it = free_list.end(); list_it != free_list.begin(); )
		{
			--list_it;
			int log2_size = 0;

			for (auto block_it = list_it->begin(); block_it != list_it->end(); )
			{
				UInt64 start = get<0>(*block_it);
				UInt64 end = get<1>(*block_it);
				UInt64 size = end - start + 1;
				log2_size = ceil(log2(size));

				if (log2_size != 9)
					break;

				if (m_rsuper_pages[log2_size] <= free_hp * 512)
					break;
			
				UInt64 random_order = 0; 
				UInt64 chunk = size / std::pow(2, random_order);
				UInt64 pages_in_block = pow(2, random_order);
				
				for (UInt64 j = 0; j < chunk; j++)
					free_list[random_order].push_back(std::make_tuple(start + j * pages_in_block, start + (j + 1) * pages_in_block - 1, false, -1));
			
				for (UInt64 now_size = log2_size; now_size > random_order; now_size--)
					m_rsuper_pages[now_size] = m_rsuper_pages[now_size] - pow(2, log2_size);

				tmp_total_pages = tmp_total_pages - pow(2, log2_size);
				block_it = list_it->erase(block_it);
			}
				
			if (log2_size != 9)
				break;
				
			if (m_rsuper_pages[log2_size] <= free_hp * 512)
				break;
		}
	}
	
	// 2) FMFI : (target_fragmentation < 0) does not consider the mTHP size (same as fragmentMemory)
	bool check_fmfi = true;
	if (target_fragmentation < 0) {
		check_fmfi = false;
		target_fragmentation = -target_fragmentation;
	}

	// The maximum order of the free block (the 2MB page is split into the blocks of the mTHP size)
	const int max_frag_order = 9;
	int cap = max_frag_order;
	if (check_fmfi && (log2_mthp_size < max_frag_order))
		cap = log2_mthp_size;

	if (num_hole < 0)
		num_hole = 0;
	if (num_hole > 511)
		num_hole = 511;

	// Take out the free 2MB regions
	std::vector<std::tuple<UInt64, UInt64, bool, UInt64>> regions;
	regions.swap(free_list[max_frag_order]);
	const UInt64 num_regions = regions.size();
	UInt64 num_fragmented = (UInt64)llround(target_fragmentation * num_regions);
	if (num_fragmented > num_regions)
		num_fragmented = num_regions;

	// Fixed seed for the reproducibility
	const unsigned int HOLE_SEED = 1;
	std::mt19937 gen(HOLE_SEED);

	// Choose the fragmented 2MB regions
	std::vector<UInt64> order(num_regions);
	for (UInt64 i = 0; i < num_regions; i++)
		order[i] = i;
	for (UInt64 i = 0; i + 1 < num_regions; i++)
		std::swap(order[i], order[i + (gen() % (num_regions - i))]);
	std::vector<bool> is_fragmented(num_regions, false);
	for (UInt64 i = 0; i < num_fragmented; i++)
		is_fragmented[order[i]] = true;

	// Positions of the pages in a 2MB region (partially shuffled for every fragmented region)
	std::vector<int> position(512);
	for (int i = 0; i < 512; i++)
		position[i] = i;

	UInt64 num_total_hole = 0;
	for (UInt64 r = 0; r < num_regions; r++)
	{
		UInt64 start = get<0>(regions[r]);

		// Intact 2MB region : Keep it as the blocks of the maximum size
		if (!is_fragmented[r])
		{
			UInt64 pages_in_block = (UInt64)1 << cap;
			UInt64 chunk = (UInt64)512 >> cap;
			for (UInt64 j = 0; j < chunk; j++)
				free_list[cap].push_back(std::make_tuple(start + j * pages_in_block, start + (j + 1) * pages_in_block - 1, false, -1));
			continue;
		}

		// Fragmented 2MB region : Choose random holes
		for (int i = 0; i < num_hole; i++)
			std::swap(position[i], position[i + (gen() % (512 - i))]);
		std::vector<int> holes(position.begin(), position.begin() + num_hole);
		std::sort(holes.begin(), holes.end());
		holes.push_back(512);	// Sentinel

		// The free pages between the holes are split into the aligned blocks
		int now = 0;
		for (size_t h = 0; h < holes.size(); h++)
		{
			int limit = holes[h];
			while (now < limit)
			{
				int k = cap;
				while ((k > 0) && (((now & ((1 << k) - 1)) != 0) || (now + (1 << k) > limit)))
					k--;
				UInt64 pages_in_block = (UInt64)1 << k;
				free_list[k].push_back(std::make_tuple(start + now, start + now + pages_in_block - 1, false, -1));
				now += pages_in_block;
			}

			// The hole is a free 4KB page (it only cuts the contiguity of the free blocks)
			if (limit < 512)
				free_list[0].push_back(std::make_tuple(start + limit, start + limit, false, -1));
			now = limit + 1;
		}
		num_total_hole += num_hole;
	}

	// Update the counters (the holes are free 4KB pages, so m_free_pages is not changed)
	for (int j = 1; j < 10; j++)
	{
		UInt64 pages = 0;
		for (size_t o = j; o < free_list.size(); o++)
			for (const auto &block : free_list[o])
				pages += get<1>(block) - get<0>(block) + 1;
		m_rsuper_pages[j] = pages;
	}

	std::cout << "[BUDDY] 2MB regions: " << num_regions << " (fragmented: " << num_fragmented << ", intact: " << num_regions - num_fragmented << ")" << std::endl;
	std::cout << "[BUDDY] Max order of the free block: " << cap << std::endl;
	std::cout << "[BUDDY] Holes: " << num_total_hole << std::endl;
	for (size_t i = 0; i < free_list.size(); i++)
		std::cout << "free_list size[" << i << "]: " << free_list[i].size() << std::endl;

	double tmp = getLargePageRatio();
	std::cout << "[BUDDY] Initialized memory with final fragmentation: " << tmp << std::endl;
	std::cout << "[BUDDY] Free pages: " << m_free_pages << std::endl;
	std::cout << "[BUDDY] Free pages in (MB): " << m_free_pages * 4 / 1024 << std::endl;
	return;
}

UInt64 Buddy::allocate(UInt64 bytes, UInt64 address, UInt64 core_id)
{

	int ind = ceil(log2(bytes / 4096));
	int i;

	for (i = ind; i <= m_max_order; i++)
	{
		if (free_list[i].size() != 0)
			break;
	}
	if (i == m_max_order + 1)
	{
#ifdef DEBUG_BUDDY
		log_file << "[Buddy] No free page inside memory" << std::endl;
#endif
		return static_cast<UInt64>(-1);
	}
	else
	{
		std::tuple<UInt64, UInt64, bool, UInt64> temp;

#ifdef DEBUG_BUDDY
		log_file << "[Buddy] Found free page in order " << i << std::endl;
#endif
		temp = free_list[i].back();
		free_list[i].pop_back();
		i--;


		// Split the block into smaller blocks until we reach the desired size

		while (i >= ind)
		{

			std::tuple<UInt64, UInt64, bool, UInt64> pair1, pair2;

			pair1 = std::make_tuple(get<0>(temp), get<0>(temp) + (get<1>(temp) - get<0>(temp)) / 2, false, -1);
			pair2 = std::make_tuple(get<0>(temp) + (get<1>(temp) - get<0>(temp)) / 2 + 1, get<1>(temp), false, -1);

			assert((get<1>(pair2) - get<0>(pair2) + 1) == pow(2, i));

			free_list[i].push_back(pair1);
			free_list[i].push_back(pair2);
			temp = free_list[i].back();
			free_list[i].pop_back();
			i--;
		}
#ifdef DEBUG_BUDDY
		log_file << "[Buddy] Allocated " << bytes << " bytes at address " << get<0>(temp) << std::endl;
#endif
		m_free_pages -= pow(2, ind);
		return get<0>(temp);
	}
	assert(false);
	return static_cast<UInt64>(-1);

}


std::pair<IntPtr,int> Buddy::allocate_contiguous(UInt64 size, UInt64 app_id)
{

	int ind = ceil(log2(size / 4096));
	int i;

	int largest_order = -1;

#ifdef DEBUG_BUDDY
	log_file << "[Buddy] Allocating " << size << " bytes for app " << app_id << std::endl;
	log_file << "[Buddy] Requested order: " << ind << std::endl;
#endif
	// Search for high order blocks first
	for (i = ind; i <= m_max_order; i++)
	{
		if (free_list[i].size() != 0)
			break;

	}

	if (i == m_max_order + 1)
	{
#ifdef DEBUG_BUDDY
		log_file << "[Buddy] I can't provide such a large contiguous memory" << std::endl;
#endif
		// Provide the largest contiguous memory available

		for (i=0; i <= m_max_order; i++)
		{
			if (free_list[i].size() >0)
			{
				largest_order = i;
			}
		}

		if (largest_order == -1)
		{
#ifdef DEBUG_BUDDY
			log_file << "[Buddy] No free page inside memory" << std::endl;
#endif
			return std::make_pair((UInt64)-1, -1);
		}
		else
		{
#ifdef DEBUG_BUDDY
			log_file << "[Buddy] Found free block in order " << largest_order << std::endl;
#endif
			std::tuple<UInt64, UInt64, bool, UInt64> temp = free_list[largest_order].back();
			free_list[largest_order].pop_back();
			m_free_pages -= pow(2, largest_order);
			return std::make_pair(get<0>(temp), get<1>(temp) - get<0>(temp) + 1);

		}

	}
	else
	{
		std::tuple<UInt64, UInt64, bool, UInt64> temp;
		std::vector<std::tuple<UInt64, UInt64, bool, UInt64>> temp_list;

#ifdef DEBUG_BUDDY
		log_file << "[Buddy] Found free block in high order " << i << " and requested order is: " << ind << std::endl;
#endif
		temp = free_list[i].back();
		free_list[i].pop_back();

		i--;

		// Split the block into smaller blocks until we reach the desired size
#ifdef DEBUG_BUDDY
		log_file << "[Buddy] Splitting block into smaller blocks" << std::endl;
#endif

		while (i >= ind)
		{

			std::tuple<UInt64, UInt64, bool, UInt64> pair1, pair2;

#ifdef DEBUG_BUDDY
			log_file << "[Buddy] Splitting block into smaller blocks of order " << i << std::endl;
			log_file << "[Buddy] Block start: " << get<0>(temp) << " Block end: " << get<1>(temp) << std::endl;
#endif

			pair1 = std::make_tuple(get<0>(temp), get<0>(temp) + (get<1>(temp) - get<0>(temp)) / 2, false, -1);
			pair2 = std::make_tuple(get<0>(temp) + (get<1>(temp) - get<0>(temp)) / 2 + 1, get<1>(temp), false, -1);

			assert((get<1>(pair2) - get<0>(pair2) + 1) == pow(2, i));

			free_list[i].push_back(pair1);
			free_list[i].push_back(pair2);
			temp = free_list[i].back();
			free_list[i].pop_back();
			i--;
		}

#ifdef DEBUG_BUDDY
		log_file << "[Buddy] Allocated " << size << " bytes at address " << get<0>(temp) << std::endl;
#endif

		m_free_pages -= pow(2, ind);

#ifdef DEBUG_BUDDY
		log_file << "[Buddy] Updated m_free_pages = " << m_free_pages << std::endl;
		log_file << "[Buddy] Returning address: " << get<0>(temp) << " and size: " << get<1>(temp) - get<0>(temp) + 1 << std::endl;
#endif

		return std::make_pair(get<0>(temp), get<1>(temp) - get<0>(temp) + 1);
		 
	}

}

// TODO[ABC_mTHP] : support mTHP
std::tuple<UInt64, UInt64, bool, UInt64> Buddy::reserve_2mb_page(UInt64 address, UInt64 core_id)
{
	// check if there is a 2MB region available
#ifdef DEBUG_BUDDY
	log_file << "DEBUG_BUDDY: Checking for 2MB region in free_list[9]" << std::endl;
#endif

	if (free_list[log2_mthp_size].size() > 0)
	{

#ifdef DEBUG_BUDDY
	log_file << "DEBUG_BUDDY: 2MB region available in free_list[9]" << std::endl;
#endif
		// get the 2MB region
		std::tuple<UInt64, UInt64, bool, UInt64> temp = free_list[log2_mthp_size].back();
		free_list[log2_mthp_size].pop_back();

#ifdef DEBUG_BUDDY
	log_file << "DEBUG_BUDDY: Retrieved and removed 2MB region from free_list[9]" << std::endl;
#endif

		return temp;
	}
	else {

#ifdef DEBUG_BUDDY
	log_file << "DEBUG_BUDDY: No 2MB region available in free_list[9], checking higher orders" << std::endl;
#endif

		for (int i = log2_mthp_size + 1; i <= m_max_order; i++)
		{
			if (free_list[i].size() > 0)
			{

#ifdef DEBUG_BUDDY
			log_file << "DEBUG_BUDDY: Region available in free_list[" << i << "]" << std::endl;
#endif
				std::tuple<UInt64, UInt64, bool, UInt64> temp = free_list[i].front();
				free_list[i].erase(free_list[i].begin());
				UInt64 start = get<0>(temp);
				UInt64 end = get<1>(temp);
				UInt64 size = end - start + 1;
				UInt64 chunk = size / pow(2, log2_mthp_size);
				UInt64 pages_in_block = pow(2, log2_mthp_size);

		#ifdef DEBUG_BUDDY
				log_file << "DEBUG_BUDDY: Splitting region from free_list[" << i << "] into 2MB chunks" << std::endl;
		#endif

				for (UInt64 j = 0; j < chunk; j++)
				{
					free_list[log2_mthp_size].push_back(std::make_tuple(start + j * pages_in_block, start + (j + 1) * pages_in_block - 1, false, -1));
					assert(get<0>(free_list[log2_mthp_size].back()) == (start + j * pages_in_block));
		#ifdef DEBUG_BUDDY
					log_file << "DEBUG_BUDDY: Added 2MB chunk to free_list[9], start = " << (start + j * pages_in_block) << std::endl;
		#endif
				}
				temp = free_list[log2_mthp_size].back();
				free_list[log2_mthp_size].pop_back();
		#ifdef DEBUG_BUDDY
				log_file << "DEBUG_BUDDY: Retrieved and removed 2MB region from free_list[9] after splitting" << std::endl;
				log_file << "DEBUG_BUDDY: Returning 2MB region from 4KB start page: " << get<0>(temp) << " and end page: " << get<1>(temp) << std::endl;
		#endif

				return temp;
			}
		}
	}

	#ifdef DEBUG_BUDDY
		log_file << "DEBUG_BUDDY: No region available, returning nullptr" << std::endl;
	#endif

	return std::make_tuple(-1, 0, false, 0);

}

std::tuple<UInt64, UInt64, bool, UInt64> Buddy::reserve_page(UInt64 address, UInt64 core_id, UInt64 log2_page_size)
{
	// check if there is a 2MB region available
	if (free_list[log2_page_size].size() > 0)
	{
		std::tuple<UInt64, UInt64, bool, UInt64> temp = free_list[log2_page_size].back();
		free_list[log2_page_size].pop_back();

		return temp;
	}
	else {
		for (int i = log2_page_size + 1; i <= m_max_order; i++)
		{
			if (free_list[i].size() > 0)
			{
				std::tuple<UInt64, UInt64, bool, UInt64> temp = free_list[i].front();
				free_list[i].erase(free_list[i].begin());
				UInt64 start = get<0>(temp);
				UInt64 end = get<1>(temp);
				UInt64 size = end - start + 1;
				UInt64 chunk = size / pow(2, log2_page_size);
				UInt64 pages_in_block = pow(2, log2_page_size);

				for (UInt64 j = 0; j < chunk; j++)
				{
					free_list[log2_page_size].push_back(std::make_tuple(start + j * pages_in_block, start + (j + 1) * pages_in_block - 1, false, -1));
					assert(get<0>(free_list[log2_page_size].back()) == (start + j * pages_in_block));
				}
				temp = free_list[log2_page_size].back();
				free_list[log2_page_size].pop_back();
				return temp;
			}
		}
	}

	return std::make_tuple(-1, 0, false, 0);
}

void Buddy::free(UInt64 start, UInt64 end)
{
	int order = ceil(log2((end - start + 1)));
	int i = order;

	#ifdef DEBUG_BUDDY
		log_file << "Debug: Calculated order = " << order << std::endl;
	#endif

	std::tuple<UInt64, UInt64, bool, UInt64> temp = std::make_tuple(start, end, false, -1);

	#ifdef DEBUG_BUDDY
		log_file << "Debug: Created tuple with start = " << start << " and end = " << end << std::endl;
	#endif

	free_list[i].push_back(temp);

	#ifdef DEBUG_BUDDY
		log_file << "Debug: Pushed tuple to free_list[" << i << "]" << std::endl;
	#endif

	m_free_pages += pow(2, i);

	#ifdef DEBUG_BUDDY
		log_file << "Debug: Updated m_free_pages = " << m_free_pages << std::endl;
	#endif
}


double Buddy::getAverageSizeRatio()
{
	std::vector<UInt64> blockSizes;

	// Collect sizes of all free blocks
	for (const auto &list : free_list)
	{
		for (const auto &block : list)
		{
			// check if the block is contiguous
			blockSizes.push_back(get<1>(block) - get<0>(block) + 1);
		}
	}

	// Sort block sizes in descending order
	std::sort(blockSizes.rbegin(), blockSizes.rend());

	// Calculate average of top 50 blocks
	UInt64 totalSize = 0;
	int count = 0;
	for (auto size : blockSizes)
	{
		totalSize += size;
		count++;
		if (count == 50)
			break;
	}

	double averageSize = (count > 0) ? (double)totalSize / count : 0.0;
	return averageSize / pow(2, m_max_order - 3);
}

double Buddy::getLargePageRatio()
{
	int numberOfLargePages = 0;

	// Collect number of 2MB pages based on the free list
	for (const auto &list : free_list)
	{
		for (const auto &block : list)
		{
			if ((get<1>(block) - get<0>(block) + 1) >= 512)
			{
				numberOfLargePages += (get<1>(block) - get<0>(block) + 1) / 512;
			}
		}
	}

	// calculate the ratio of available large pages to the total number of 2MB pages
	double largePageRatio = (double)numberOfLargePages / (m_total_pages / 512);
	m_frag_factor = largePageRatio;
	return largePageRatio;
}

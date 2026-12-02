#include "dpt_buddy.h"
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
DptBuddy::DptBuddy(int memory_size, int max_order, int kernel_size, String frag_type, int mthp_size, int free_hp) :
m_memory_size(memory_size),  m_max_order(max_order), m_kernel_size(kernel_size),  m_frag_type(frag_type), mthp_size(mthp_size), log2_mthp_size(log2(mthp_size)), free_hp(free_hp)
{
	log_file_name = "buddy.log";
	log_file.open(log_file_name);

#ifdef DEBUG_BUDDY
	log_file << "------ [DptBuddy] Initializing free lists ------" << std::endl;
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
		frag_fun = &DptBuddy::getAverageSizeRatio;
	}
	else if (frag_type == "largepage")
	{
		frag_fun = &DptBuddy::getLargePageRatio;
	}
	else
	{ // default is getLargePageRatio
		frag_fun = &DptBuddy::getLargePageRatio;
	}

	std::cout << "[DptBuddy] Memory Size: " << m_memory_size << std::endl;
	std::cout << "[DptBuddy] Maxorder: " << max_order << std::endl;
	std::cout << "[DptBuddy] free_hp: " << free_hp << std::endl;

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

	std::cout << "[DptBuddy] 4KB pages in memory: " << total_mem_in_pages << std::endl;
	std::cout << "[DptBuddy] 2MB pages in memory: " << total_mem_in_pages / 512 << std::endl;
	std::cout << "[DptBuddy] 1GB pages in memory: " << total_mem_in_pages / 512 / 512 << std::endl;

	// Initialize the free list with all the pages in memory
	while (current_free < static_cast<UInt64>(m_memory_size * 1024 / 4))
	{
		while (available_mem_in_pages >= pages_in_block)
		{
#ifdef DEBUG_BUDDY
			log_file << "[DptBuddy] Adding block of size " << pages_in_block << " at address " << current_free << std::endl; 
#endif
			free_list[current_order].push_back(std::make_tuple(current_free, current_free + pages_in_block - 1, false, -1));
			current_free += pages_in_block;
			available_mem_in_pages -= pages_in_block;
		}
#ifdef DEBUG_BUDDY_BUDDY_SIMPLE_THP
		log_file << "[DptBuddy] Order " << current_order << " has " << free_list[current_order].size() << " blocks" << std::endl;
#endif
		current_order--;
		pages_in_block = static_cast<UInt64>(pow(2, current_order));
	}
#ifdef DEBUG_BUDDY
	log_file << "[DptBuddy] Initialization done" << std::endl;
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
void DptBuddy::fragmentMemory(double target_fragmentation, int tmp_free_hp)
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

UInt64 DptBuddy::allocate(UInt64 bytes, UInt64 address, UInt64 core_id, bool is_pt)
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
		log_file << "[DptBuddy] No free page inside memory" << std::endl;
#endif
		return static_cast<UInt64>(-1);
	}
	else
	{
		std::tuple<UInt64, UInt64, bool, UInt64> temp;

#ifdef DEBUG_BUDDY
		log_file << "[DptBuddy] Found free page in order " << i << std::endl;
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
		log_file << "[DptBuddy] Allocated " << bytes << " bytes at address " << get<0>(temp) << std::endl;
#endif
		m_free_pages -= pow(2, ind);


		// TODO[DPT] : allocation map management
		/*
		if (!is_pt) {
			UInt64 shift = static_cast<UInt64>(std::log2(bytes));
			insert_allocation(temp, (address >> shift) << shift);
		}
		*/

		return get<0>(temp);
	}
	assert(false);
	return static_cast<UInt64>(-1);
}


// TODO[DPT] : Allocate page table
std::tuple<UInt64, int, UInt64, UInt64> DptBuddy::pt_allocate(UInt64 bytes, UInt64 address, UInt64 core_id)
{

	// 1. Set ppn
	IntPtr hash_value = hashFunction(address >> 21);
	
	// 2. Find free ppn
	for (auto list_it = free_list.end(); list_it != free_list.begin(); )
	{
		--list_it;
		for (auto block_it = list_it->begin(); block_it != list_it->end(); ++block_it)
		{
			UInt64 start = get<0>(*block_it);
			UInt64 end = get<1>(*block_it);

			const UInt64 strides[] = {1, 512, 512ULL * 512};

			 for (UInt64 stride : strides)
			 {
				 for (UInt64 diff = 1; diff <= 16; ++diff)
				 {
					UInt64 candidate = hash_value + diff * stride;
					if ((start <= candidate) && (candidate <= end))
					{
						auto temp = *block_it;
						list_it->erase(block_it);

						UInt64 current_order = static_cast<UInt64>(std::distance(free_list.begin(), list_it));
						while (current_order > 0)
						{
							UInt64 next_order = current_order - 1;
							UInt64 block_start = std::get<0>(temp);
							UInt64 block_end   = std::get<1>(temp);
							UInt64 midpoint = block_start + (block_end - block_start) / 2;

							auto left = std::make_tuple(block_start, midpoint, false, static_cast<UInt64>(-1));
							auto right = std::make_tuple(midpoint + 1, block_end, false, static_cast<UInt64>(-1));

							temp = (hash_value <= midpoint) ? left : right;
							auto not_temp = (hash_value <= midpoint) ? right : left;

							free_list[next_order].push_back(not_temp);
							current_order = next_order;
						}

						m_free_pages -= 1;
						return std::make_tuple(candidate, 0, -1, -1);
					}
				 }
			}
		}
	}

	// 3. Not Find : try migration
	auto [candidate, vpn] = find_and_split_allocation(address);
	if (candidate != static_cast<IntPtr>(-1))
	{
		// migrate
		auto ppn = allocate(bytes, vpn << 12, core_id, false);
		return std::make_tuple(candidate, 1, static_cast<IntPtr>(vpn << 12), ppn);
	}
	
	// 4. Not Find : allocate instead of migration
	return std::make_tuple(allocate(bytes, address, core_id, true), 2, -1, -1);
}

std::pair<IntPtr,int> DptBuddy::allocate_contiguous(UInt64 size, UInt64 app_id)
{

	int ind = ceil(log2(size / 4096));
	int i;

	int largest_order = -1;

#ifdef DEBUG_BUDDY
	log_file << "[DptBuddy] Allocating " << size << " bytes for app " << app_id << std::endl;
	log_file << "[DptBuddy] Requested order: " << ind << std::endl;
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
		log_file << "[DptBuddy] I can't provide such a large contiguous memory" << std::endl;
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
			log_file << "[DptBuddy] No free page inside memory" << std::endl;
#endif
			return std::make_pair((UInt64)-1, -1);
		}
		else
		{
#ifdef DEBUG_BUDDY
			log_file << "[DptBuddy] Found free block in order " << largest_order << std::endl;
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
		log_file << "[DptBuddy] Found free block in high order " << i << " and requested order is: " << ind << std::endl;
#endif
		temp = free_list[i].back();
		free_list[i].pop_back();

		i--;

		// Split the block into smaller blocks until we reach the desired size
#ifdef DEBUG_BUDDY
		log_file << "[DptBuddy] Splitting block into smaller blocks" << std::endl;
#endif

		while (i >= ind)
		{

			std::tuple<UInt64, UInt64, bool, UInt64> pair1, pair2;

#ifdef DEBUG_BUDDY
			log_file << "[DptBuddy] Splitting block into smaller blocks of order " << i << std::endl;
			log_file << "[DptBuddy] Block start: " << get<0>(temp) << " Block end: " << get<1>(temp) << std::endl;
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
		log_file << "[DptBuddy] Allocated " << size << " bytes at address " << get<0>(temp) << std::endl;
#endif

		m_free_pages -= pow(2, ind);

#ifdef DEBUG_BUDDY
		log_file << "[DptBuddy] Updated m_free_pages = " << m_free_pages << std::endl;
		log_file << "[DptBuddy] Returning address: " << get<0>(temp) << " and size: " << get<1>(temp) - get<0>(temp) + 1 << std::endl;
#endif

		return std::make_pair(get<0>(temp), get<1>(temp) - get<0>(temp) + 1);
		 
	}

}

// TODO[ABC_mTHP] : support mTHP
std::tuple<UInt64, UInt64, bool, UInt64> DptBuddy::reserve_2mb_page(UInt64 address, UInt64 core_id)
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

std::tuple<UInt64, UInt64, bool, UInt64> DptBuddy::reserve_page(UInt64 address, UInt64 core_id, UInt64 log2_page_size)
{
	// check if there is a 2MB region available
	if (free_list[log2_page_size].size() > 0)
	{
		std::tuple<UInt64, UInt64, bool, UInt64> temp = free_list[log2_page_size].back();
		free_list[log2_page_size].pop_back();

		// TODO[DPT] : allocation map management
		// insert_allocation(temp, (address >> (12 + log2_page_size) << (12 + log2_page_size)));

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

				// TODO[DPT] : allocation map management
				// insert_allocation(temp, (address >> (12 + log2_page_size) << (12 + log2_page_size)));

				return temp;
			}
		}
	}

	return std::make_tuple(-1, 0, false, 0);
}

void DptBuddy::free(UInt64 start, UInt64 end)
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


double DptBuddy::getAverageSizeRatio()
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

double DptBuddy::getLargePageRatio()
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

IntPtr DptBuddy::hashFunction(IntPtr address)
{
	IntPtr result = CityHash64((const char *)&address, 8) % (free_hp * 512);
	return result;
}

void DptBuddy::insert_allocation(const std::tuple<UInt64, UInt64, bool, UInt64>& allocation_result, UInt64 address)
{
	UInt64 start_ppn = std::get<0>(allocation_result);
	UInt64 end_ppn   = std::get<1>(allocation_result);

	auto position = std::lower_bound(allocation_map.begin(), allocation_map.end(), start_ppn, [](const auto& entry, UInt64 value) { return std::get<0>(entry) < value;});
	allocation_map.emplace(position, start_ppn, end_ppn, address);
}

std::pair<IntPtr, IntPtr> DptBuddy::find_and_split_allocation(UInt64 address)
{
	const UInt64 hash_value = hashFunction(address >> 21);
	const UInt64 strides[] = {1, 512, 512ULL * 512};

	for (UInt64 stride : strides)
	{
		const UInt64 min_candidate = hash_value + stride;
		const UInt64 max_candidate = hash_value + 16 * stride;

		auto it = std::lower_bound(
			allocation_map.begin(),
			allocation_map.end(),
			min_candidate,
			[](const auto& entry, UInt64 value) {
			return std::get<1>(entry) < value;
		});

		for (; it != allocation_map.end(); ++it)
		{
			const UInt64 start_ppn = std::get<0>(*it);
			const UInt64 end_ppn   = std::get<1>(*it);
			const UInt64 old_vpn   = std::get<2>(*it);

			if (start_ppn > max_candidate)
				break;

			const UInt64 target = std::max(start_ppn, min_candidate);
			const UInt64 diff = (target - hash_value + stride - 1) / stride;

			if (diff < 1 || diff > 16)
			    continue;

			const UInt64 candidate = hash_value + diff * stride;

			if (candidate > end_ppn)
			    continue;

			const UInt64 vpn = old_vpn + (candidate - start_ppn);
			const std::size_t index = it - allocation_map.begin();

			allocation_map.erase(allocation_map.begin() + index);

			if (start_ppn < candidate)
				allocation_map.insert(allocation_map.begin() + index, {start_ppn, candidate - 1, old_vpn});

			if (candidate < end_ppn)
			{
				const std::size_t right_index = index + (start_ppn < candidate ? 1 : 0);

				allocation_map.insert(allocation_map.begin() + right_index, {candidate + 1, end_ppn, vpn + 1});
			}

			return {static_cast<IntPtr>(candidate), static_cast<IntPtr>(vpn)};
		}
	}

	return {static_cast<IntPtr>(-1), static_cast<IntPtr>(-1)};
}


#include "gtsm_buddy.h"
#include "fixed_types.h"
#include <vector>
#include <tuple>
#include <string>
#include <iostream>
#include <cmath>
#include <random>
#include <cassert>
#include <algorithm>
#include <bitset> 


// #define DEBUG_BUDDY 


using namespace std;

// TODO[ABC_mTHP] : store mTHP size
GtsmBuddy::GtsmBuddy(int memory_size, int max_order, int kernel_size, String frag_type, int mthp_size) :
m_memory_size(memory_size),  m_max_order(max_order), m_kernel_size(kernel_size),  m_frag_type(frag_type), mthp_size(mthp_size), log2_mthp_size(log2(mthp_size))

{
	log_file_name = "buddy.log";
	log_file.open(log_file_name);

#ifdef DEBUG_BUDDY
	log_file << "------ [GtsmBuddy] Initializing free lists ------" << std::endl;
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
		frag_fun = &GtsmBuddy::getAverageSizeRatio;
	}
	else if (frag_type == "largepage")
	{
		frag_fun = &GtsmBuddy::getLargePageRatio;
	}
	else
	{ // default is getLargePageRatio
		frag_fun = &GtsmBuddy::getLargePageRatio;
	}

	std::cout << "[GtsmBuddy] Memory Size: " << m_memory_size << std::endl;
	std::cout << "[GtsmBuddy] Maxorder: " << max_order << std::endl;

	// TODO[Gtsm]
	// UInt64 pages_in_block = static_cast<UInt64>(pow(2, m_max_order)); // start with max
	// UInt64 current_order = m_max_order;
	
	// Chunk size = 8MB 
	UInt64 pages_in_block = static_cast<UInt64>(pow(2, 14)); // start with max
	UInt64 current_order = 14;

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

	std::cout << "[GtsmBuddy] 4KB pages in memory: " << total_mem_in_pages << std::endl;
	std::cout << "[GtsmBuddy] 2MB pages in memory: " << total_mem_in_pages / 512 << std::endl;
	std::cout << "[GtsmBuddy] 1GB pages in memory: " << total_mem_in_pages / 512 / 512 << std::endl;

	// Initialize the free list with all the pages in memory
	while (current_free < static_cast<UInt64>(m_memory_size * 1024 / 4))
	{
		while (available_mem_in_pages >= pages_in_block)
		{
#ifdef DEBUG_BUDDY
			log_file << "[GtsmBuddy] Adding block of size " << pages_in_block << " at address " << current_free << std::endl; 
#endif
			// TODO[Gtsm]
			// free_list[current_order].push_back(std::make_tuple(current_free, current_free + pages_in_block - 1, false, -1));
			if (current_order == 14) 
			{
				chunk_list.push_back(std::make_tuple(current_free, std::bitset<64>()));
				current_free += pages_in_block;
				available_mem_in_pages -= pages_in_block;
			}
			else
				free_list[current_order].push_back(std::make_tuple(current_free, current_free + pages_in_block - 1, false, -1));
		}
#ifdef DEBUG_BUDDY_BUDDY_SIMPLE_THP
		log_file << "[GtsmBuddy] Order " << current_order << " has " << free_list[current_order].size() << " blocks" << std::endl;
#endif
		// TODO[Gtsm]
		// current_order--;
		current_order = 0;
		pages_in_block = static_cast<UInt64>(pow(2, current_order));
	}
#ifdef DEBUG_BUDDY
	log_file << "[GtsmBuddy] Initialization done" << std::endl;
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
void GtsmBuddy::fragmentMemory(double target_fragmentation, int free_hp)
{
	// TODO[ABC_mTHP] : Make fragmentation in supepage
	std::cout << "[GtsmBuddy] Fragmenting memory to achieve FMFI: " << target_fragmentation << std::endl;
	std::cout << "[GtsmBuddy] MTHP SIZE: " << log2_mthp_size << std::endl;

	// Set free huge page
	std::cout << "Set free huge page: " << free_hp << std::endl;
	std::cout << "[BUDDY] Chunk List Size(1) is : " << chunk_list.size() << std::endl;
	UInt64 tmp_total_pages = m_total_pages;
	if (free_hp) 
	{
		while (chunk_list.size() > free_hp / 4)
		{
			chunk_list.pop_back();
			m_free_pages =- 512 * 8;
		}
	}
	std::cout << "[BUDDY] Chunk List Size(2) is " << chunk_list.size() << std::endl;

	// Init current_frag
	if (target_fragmentation < 0)
		target_fragmentation = -target_fragmentation;

	double allocation_ratio = 1 - pow((1 - target_fragmentation), 1.0 / 512.0);
	double block_alive_ratio = pow((1-allocation_ratio), 64);
	double chunk_alive_ratio = 0.0;

	for (int remain = 32; remain <= 64; ++remain) {
		chunk_alive_ratio += std::tgamma(65)
			/ (std::tgamma(remain + 1) * std::tgamma(65 - remain))
			* std::pow(block_alive_ratio, remain)
			* std::pow(1.0 - block_alive_ratio, 64 - remain);
	}

	std::cout << "[BUDDY] Chunk Alive Ratio is " << chunk_alive_ratio << std::endl;

	// Split chunk
	std::random_device rd;
	std::mt19937 gen(rd());
	std::uniform_real_distribution<double> dist(0.0, 1.0);

	for (auto it = chunk_list.begin(); it != chunk_list.end();) {
		if (chunk_alive_ratio < dist(gen)) {
			const auto temp = *it;
			UInt64 base_ppn = std::get<0>(temp);

			for (UInt64 index = 0; index < 2048; index = index + 512) {
				UInt64 now_ppn = base_ppn + index;

				auto free_entry = std::make_tuple(now_ppn, now_ppn + 511, false, -1);
				free_list[9].push_back(free_entry);
			}

			it = chunk_list.erase(it);
		} 
		else
			++it;
	}

	std::cout << "[BUDDY] Chunk List Size is " << chunk_list.size() << std::endl;
	std::cout << "[BUDDY] Free pages: " << m_free_pages << std::endl;
	std::cout << "[BUDDY] Free pages in (MB): " << m_free_pages * 4 / 1024 << std::endl;
	return;
}

UInt64 GtsmBuddy::allocate(UInt64 bytes, UInt64 address, UInt64 core_id)
{

	if (bytes == 4194304)
	{
		if (chunk_list.size() == 0)
			return static_cast<UInt64>(-1);
			
		std::tuple<UInt64, std::bitset<64>> temp = chunk_list.back();
		chunk_list.pop_back();

		for (UInt64 index = 1024; index < 2048; index = index + 512) 
		{
			UInt64 now_ppn = get<0>(temp) + index;
			auto pair = std::make_tuple(now_ppn, now_ppn + 511, false, -1);
			free_list[9].push_back(pair);
		}

		// 4MB
		m_free_pages -= 1024;
		return get<0>(temp);
	}
	else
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
			log_file << "[GtsmBuddy] No free page inside memory" << std::endl;
#endif
			return static_cast<UInt64>(-1);
		}
		else
		{
			std::tuple<UInt64, UInt64, bool, UInt64> temp;

#ifdef DEBUG_BUDDY
			log_file << "[GtsmBuddy] Found free page in order " << i << std::endl;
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
			log_file << "[GtsmBuddy] Allocated " << bytes << " bytes at address " << get<0>(temp) << std::endl;
#endif
			m_free_pages -= pow(2, ind);
			return get<0>(temp);
		}
		assert(false);
		return static_cast<UInt64>(-1);
	}
}


std::pair<IntPtr,int> GtsmBuddy::allocate_contiguous(UInt64 size, UInt64 app_id)
{

	int ind = ceil(log2(size / 4096));
	int i;

	int largest_order = -1;

#ifdef DEBUG_BUDDY
	log_file << "[GtsmBuddy] Allocating " << size << " bytes for app " << app_id << std::endl;
	log_file << "[GtsmBuddy] Requested order: " << ind << std::endl;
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
		log_file << "[GtsmBuddy] I can't provide such a large contiguous memory" << std::endl;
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
			log_file << "[GtsmBuddy] No free page inside memory" << std::endl;
#endif
			return std::make_pair((UInt64)-1, -1);
		}
		else
		{
#ifdef DEBUG_BUDDY
			log_file << "[GtsmBuddy] Found free block in order " << largest_order << std::endl;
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
		log_file << "[GtsmBuddy] Found free block in high order " << i << " and requested order is: " << ind << std::endl;
#endif
		temp = free_list[i].back();
		free_list[i].pop_back();

		i--;

		// Split the block into smaller blocks until we reach the desired size
#ifdef DEBUG_BUDDY
		log_file << "[GtsmBuddy] Splitting block into smaller blocks" << std::endl;
#endif

		while (i >= ind)
		{

			std::tuple<UInt64, UInt64, bool, UInt64> pair1, pair2;

#ifdef DEBUG_BUDDY
			log_file << "[GtsmBuddy] Splitting block into smaller blocks of order " << i << std::endl;
			log_file << "[GtsmBuddy] Block start: " << get<0>(temp) << " Block end: " << get<1>(temp) << std::endl;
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
		log_file << "[GtsmBuddy] Allocated " << size << " bytes at address " << get<0>(temp) << std::endl;
#endif

		m_free_pages -= pow(2, ind);

#ifdef DEBUG_BUDDY
		log_file << "[GtsmBuddy] Updated m_free_pages = " << m_free_pages << std::endl;
		log_file << "[GtsmBuddy] Returning address: " << get<0>(temp) << " and size: " << get<1>(temp) - get<0>(temp) + 1 << std::endl;
#endif

		return std::make_pair(get<0>(temp), get<1>(temp) - get<0>(temp) + 1);
		 
	}

}

// TODO[ABC_mTHP] : support mTHP
std::tuple<UInt64, UInt64, bool, UInt64> GtsmBuddy::reserve_2mb_page(UInt64 address, UInt64 core_id)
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

std::tuple<UInt64, UInt64, bool, UInt64> GtsmBuddy::reserve_page(UInt64 address, UInt64 core_id, UInt64 log2_page_size)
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

void GtsmBuddy::free(UInt64 start, UInt64 end)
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


double GtsmBuddy::getAverageSizeRatio()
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

double GtsmBuddy::getLargePageRatio()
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

#include "ca_paging.h"
#include "fixed_types.h"
#include "simulator.h" 
#include "config.hpp"      
#include <vector>
#include <tuple>
#include <string>
#include <iostream>
#include <cmath>
#include <random>
#include <cassert>
#include <algorithm>


// #define DEBUG_CA 

using namespace std;

ContiguousAwareAllocator::ContiguousAwareAllocator(String name, UInt64 memory_size, int max_order, UInt64 kernel_size, String frag_type) 
	: PhysicalMemoryAllocator(name, memory_size, kernel_size),
	m_kernel_size(kernel_size),
	m_max_order(max_order)
{
	log_file_name = "ca_paging.log";
	log_file_name = std::string(Sim()->getConfig()->getOutputDirectory().c_str()) + "/"+ log_file_name;
	log_file.open(log_file_name);

#ifdef DEBUG_CA
	log_file << "------ [ContiguousAwareAllocator] Initializing free lists ------" << std::endl;
	log_file << std::endl;
#endif

	m_memory_size = memory_size;
	std::cout << "[CA] Memory Size: " << m_memory_size << std::endl;
	std::cout << "[CA] Kernel Size: " << m_kernel_size << std::endl;
	std::cout << "[CA] Kernel Size: " << kernel_size << std::endl;
	std::cout << "[CA] Maxorder: " << max_order << std::endl;

	UInt64 pages_in_block = static_cast<UInt64>(pow(2, m_max_order)); // start with max
	UInt64 current_order = m_max_order;

	UInt64 total_mem_in_pages = m_memory_size * 1024 / 4 - m_kernel_size * 1024 / 4;
	UInt64 available_mem_in_pages = total_mem_in_pages;
	UInt64 current_free = m_kernel_size * 1024 / 4;

	std::cout << "[CA] 4KB pages in memory: " << total_mem_in_pages << std::endl;
	std::cout << "[CA] 2MB pages in memory: " << total_mem_in_pages / 512 << std::endl;
	std::cout << "[CA] 1GB pages in memory: " << total_mem_in_pages / 512 / 512 << std::endl;

	m_total_pages = total_mem_in_pages;
	m_free_pages = m_total_pages;

	next_fit_idx = 0;
	
	std::cout << "[CA] current free: " << current_free << std::endl;
	std::cout << "[CA] m memory size: " << m_memory_size * 1024 / 4 << std::endl;
	std::cout << "[CA] pages in block: " << pages_in_block << std::endl;
	std::cout << "[CA] available_mem_in_pages: " << available_mem_in_pages << std::endl;
	while (current_free < static_cast<UInt64>(m_memory_size * 1024 / 4))
	{
		while (available_mem_in_pages >= pages_in_block)
		{
			contiguous_map.push_back(std::make_tuple(current_free, current_free + pages_in_block));
			current_free += pages_in_block;
			available_mem_in_pages -= pages_in_block;
		}
		pages_in_block = static_cast<UInt64>(pow(2, current_order));
	}

#ifdef DEBUG_CA
	log_file << "[ContiguousAwareAllocator] Initialization done" << std::endl;
#endif
}

void ContiguousAwareAllocator::fragment_memory()
{
	int free_hp = Sim()->getCfg()->getInt("perf_model/" + m_name + "/free_huge_page");
	double target_fragmentation = Sim()->getCfg()->getFloat("perf_model/" + m_name + "/target_fragmentation");
	std::cout << "[CA] Fragmenting memory to achieve FMFI: " << target_fragmentation << std::endl;
	std::cout << "[CA] Initialized memory with final fragmentation: " << free_hp << std::endl;
	std::cout << "[CA] remain contig: " << free_hp * 512 << std::endl;
	std::cout << "[CA] allocation ratio: " << double(free_hp * 512) / double(m_total_pages) << std::endl;
	std::cout << "[CA] contiguous map size: " << contiguous_map.size() << std::endl;

	// 1. Set free memory
		std::vector<std::tuple<UInt64, UInt64>> new_contiguous_map;

		UInt64 remain_contig_pages = static_cast<UInt64>(free_hp) * 512;
		if (free_hp % 2 != 0)
			remain_contig_pages += 512;
		
		for (const auto& entry : contiguous_map)
		{
			UInt64 start_pa = std::get<0>(entry);
			UInt64 final_pa = std::get<1>(entry);

			UInt64 range_pages = final_pa - start_pa;

			if (remain_contig_pages == 0)
				break;

			std::random_device rd;
			std::mt19937 gen(rd());
			std::uniform_real_distribution<double> dist(0.0, 1.0);

			double random_value = dist(gen);

			if (random_value > 0.5)
				continue;

			if (range_pages <= remain_contig_pages) 
			{
				for (UInt64 pa = start_pa; pa < final_pa; pa = pa + 1024) {
					new_contiguous_map.emplace_back(pa, pa + 1024);
					remain_contig_pages = remain_contig_pages - 1024;
				}
			}
			else 
			{
				for (UInt64 pa = start_pa; pa < start_pa + remain_contig_pages; pa = pa + 1024) {
					new_contiguous_map.emplace_back(pa, pa + 1024);
					remain_contig_pages = remain_contig_pages - 512;
				}
			}
		}
		contiguous_map = new_contiguous_map;

		// 2. Set fragment
		remain_contig_pages = static_cast<UInt64>(free_hp) * 512;
		if (free_hp % 2 != 0)
			remain_contig_pages += 512;

		UInt64 current[10]; 
		UInt64 target[10];
		
		// Init current_frag
		for (int i = 0; i < 10; i++)
			current[i] = 0;

		// Consider FMFI
		double allocation_ratio = 1 - pow((1 - target_fragmentation), 1.0 / 512.0);
		
		// For realistic fragmentation (optimization, skip small contiguity)
		target[9] = pow((1-allocation_ratio), 1024) * remain_contig_pages;
		target[8] = pow((1-allocation_ratio), 512) * remain_contig_pages;
		target[7] = pow((1-allocation_ratio), 256) * remain_contig_pages;
		target[6] = pow((1-allocation_ratio), 128) * remain_contig_pages;
		target[5] = pow((1-allocation_ratio), 64) * remain_contig_pages;
		target[4] = pow((1-allocation_ratio), 32) * remain_contig_pages;
		target[3] = pow((1-allocation_ratio), 16) * remain_contig_pages;
		target[2] = pow((1-allocation_ratio), 8) * remain_contig_pages; // 0.60 * remain_contig_pages;
		target[1] = pow((1-allocation_ratio), 4) * remain_contig_pages; // 0.70 * remain_contig_pages;
		target[0] = pow((1-allocation_ratio), 2) * remain_contig_pages; // 0.80 * remain_contig_pages;
		
		/*
		target[8] = 0.28 * remain_contig_pages;
		target[7] = 0.26 * remain_contig_pages;
		target[6] = 0.24 * remain_contig_pages;
		target[5] = 0.22 * remain_contig_pages;
		target[4] = 0.20 * remain_contig_pages;
		target[3] = 0.15 * remain_contig_pages;
		target[2] = 0.15 * remain_contig_pages;
		target[1] = 0.15 * remain_contig_pages;
		target[0] = 0.15 * remain_contig_pages;
		*/

		// 3. Fragment memory
		new_contiguous_map.clear();
		for (const auto& entry : contiguous_map)
		{
			UInt64 start_pa = std::get<0>(entry);
			UInt64 final_pa = std::get<1>(entry);

			UInt64 range_pages = final_pa - start_pa;

			/*
			for (int i = 9; i > -1; i--) {
				// std::cout << "[CA] second current[" << i << "]: " << current[i] << std::endl;
				// std::cout << "[CA] second target[" << i << "]: " << target[i] << std::endl;
				if(current[i] < target[i]) {
					for (UInt64 pa = start_pa; pa < final_pa; pa = pa + pow(2, i+1)) {
						new_contiguous_map.emplace_back(pa, pa + pow(2, i+1));
					}
					for (int j = 0; j < i + 1; j++)
						current[j] = current[j] + final_pa - start_pa;
					break;
				}
			}
			*/

			std::random_device rd;
			std::mt19937 gen(rd());
			std::uniform_real_distribution<double> dist(0.0, 1.0);

			int random_order = 9;  
			double random_value = dist(gen) * remain_contig_pages;
			if (random_value > target[0]) {
		        	random_order = -1;
			} 
			else {
				for (int i = 0; i < 9; i++) {
					if (random_value < target[i] && random_value > target[i + 1]) {
						random_order = i;
						break;
					}
				}
			}

			if (random_order < 0) {
				for (UInt64 pa = start_pa; pa < final_pa; pa++) {
					small_map.emplace_back(pa);
					current[0]++;
				}
			}
			else {
				for (UInt64 pa = start_pa; pa < final_pa; pa = pa + pow(2, random_order + 1)) 
					new_contiguous_map.emplace_back(pa, pa + pow(2, random_order + 1));
				for (int j = 0; j < random_order + 1; j++)
					current[j] = current[j] + final_pa - start_pa;
			}
		}
		contiguous_map = new_contiguous_map;

		for (int i = 0; i < 10; i++)
			std::cout << "[CA] current["<< i << "]: " << current[i] << std::endl;
		std::cout << "[CA] Initialized memory with final fragmentation: " << double(current[8] / (free_hp * 512)) << std::endl;

	std::cout << "[CA] Free pages: " << m_free_pages << std::endl;
	std::cout << "[CA] Free pages in (MB): " << m_free_pages * 4 / 1024 << std::endl;
	return;
}

UInt64 ContiguousAwareAllocator::allocate_contiguous(UInt64 address, UInt64 vma_start, UInt64 vma_end, UInt64 core_id)
{
	// 0. Optimizatio : not scan low contiguity
	UInt64 allocate_pa;
	/*
	if ((vma_end - vma_start) < 32)
	{
#ifdef DEBUG_CA
		  log_file << "[CA Paging] Small VMA" << std::endl;
#endif
		 if (small_map.empty()) {
#ifdef DEBUG_CA
			log_file << "[CA Paging] Small map empty, Allocate Small map: " << allocate_pa << std::endl;
#endif
			const auto& entry = contiguous_map[next_fit_idx];
			UInt64 start_pa = std::get<0>(entry);
			UInt64 final_pa = std::get<1>(entry);
			allocate_pa = start_pa;

			std::tuple<UInt64, UInt64> right_entry;
			auto it = contiguous_map.erase(contiguous_map.begin() + next_fit_idx);

			right_entry = std::make_tuple(allocate_pa + 1, final_pa);
			contiguous_map.insert(it, right_entry);

			/////////////
			if (allocate_pa - start_pa > 32) {
				right_entry = std::make_tuple(allocate_pa + 1, final_pa);
				contiguous_map.insert(it, right_entry);
			}
			else {
				for (UInt64 pa = allocate_pa + 1; pa < final_pa + 1; pa = pa + 1)
					small_map.emplace_back(pa);
			}
			/////////////
			
#ifdef DEBUG_CA
			log_file << "[CA Paging] Allocate at Small Map with PA: " << allocate_pa << std::endl;
			log_file << std::endl;
#endif
			return allocate_pa;
		}

		allocate_pa = std::get<0>(small_map[0]);
		small_map.erase(small_map.begin());

#ifdef DEBUG_CA
			log_file << "[CA Paging] Allocate at Small Map with PA: " << allocate_pa << std::endl;
			log_file << std::endl;
#endif
		return allocate_pa;
	}

#ifdef DEBUG_CA
	log_file << "[CA Paging] Large VMA" << std::endl;
#endif
	*/

	// 1. Scan vma_map
	bool vma_found = false;
	UInt64 vma_size = vma_end - vma_start;
	UInt64 va = address >> 12;
	for (const auto& entry : vma_map)
	{
		UInt64 start_va = std::get<0>(entry);
		UInt64 final_va = std::get<1>(entry);

		if (start_va <= va && va < final_va) {
			vma_found = true;
			allocate_pa = std::get<2>(entry) + ((address >> 12) - vma_start);
			vma_size = final_va - start_va;
#ifdef DEBUG_CA
			log_file << "[CA Paging] Find VMA" << std::endl;
			log_file << "[CA Paging] Try allocate with PA: " << allocate_pa << std::endl;
#endif
			break;
		}
	}

	// 2. Scan contiguous map
	UInt64 allocate_idx;
	UInt64 start_pa;
	UInt64 final_pa;
	bool allocate_found = false;
	if (!vma_found)
	{
		// scan contiguous map
		UInt64 largest_size = 0;
		UInt64 largest_idx = 0;
		size_t idx = 0;
		for (UInt64 count = 0; count < contiguous_map.size(); count++)
		{
			idx = (next_fit_idx + count) % contiguous_map.size();
			const auto& entry = contiguous_map[idx];

			start_pa = std::get<0>(entry);
			final_pa = std::get<1>(entry);
			UInt64 contig_size = final_pa - start_pa + 1; 

			if (contig_size >= vma_size)
			{
				next_fit_idx = (idx + 2) % contiguous_map.size();

				allocate_idx = idx;
				allocate_found = true;

				allocate_pa = start_pa + ((address >> 12) - vma_start);
				vma_map.push_back(std::make_tuple(vma_start, vma_end, start_pa));
#ifdef DEBUG_CA
				log_file << "[CA Paging] Find First VMA" << std::endl;
				log_file << "[CA Paging] Contig size is larger than VMA size" << std::endl;
				log_file << "[CA Paging] Try allocate with PA: " << allocate_pa << std::endl;
#endif
				break;
			}
			
			if (contig_size > largest_size)
			{
				largest_size = contig_size;
				largest_idx = idx;
			}
		}

		if (!allocate_found) 
		{
			next_fit_idx = (idx + 2) % contiguous_map.size();

			start_pa = std::get<0>(contiguous_map[largest_idx]);
			allocate_pa = start_pa + ((address >> 12) - vma_start);
			vma_map.push_back(std::make_tuple(vma_start, vma_end, start_pa));
			
			allocate_idx = largest_idx;
			allocate_found = true;
#ifdef DEBUG_CA
			log_file << "[CA Paging] Find First VMA" << std::endl;
			log_file << "[CA Paging] Contig size is smaller than VMA size" << std::endl;
			log_file << "[CA Paging] Try allocate with PA: " << allocate_pa << std::endl;
#endif
		}
	}

	if (!allocate_found)
	{
		for (UInt64 i = 0; i < contiguous_map.size(); i++)
		{
			const auto& entry = contiguous_map[i];
			UInt64 start_pa = std::get<0>(entry);
			UInt64 final_pa = std::get<1>(entry);
			if (allocate_pa < start_pa)
				break;

			if (final_pa < allocate_pa)
				continue;
			
			if ((start_pa <= allocate_pa) && (allocate_pa <= final_pa))
			{
				allocate_idx = i;
				allocate_found = true;
				break;
			}
		}
	}

	// 3. Allocate
	if (allocate_found) 
	{
#ifdef DEBUG_CA
		log_file << "[CA Paging] Success CA-paging " << std::endl;
		log_file << "[CA Paging] Try allocate with PA: " << allocate_pa << std::endl;
#endif
		UInt64 start_pa = std::get<0>(contiguous_map[allocate_idx]);
		UInt64 final_pa = std::get<1>(contiguous_map[allocate_idx]);
		
		bool has_left  = (start_pa < allocate_pa);
		bool has_right = (allocate_pa < final_pa);

		std::tuple<UInt64, UInt64> left_entry;
		std::tuple<UInt64, UInt64> right_entry;

		if (has_left)
			left_entry = std::make_tuple(start_pa, allocate_pa - 1);

		if (has_right)
			right_entry = std::make_tuple(allocate_pa + 1, final_pa);

		auto it = contiguous_map.erase(contiguous_map.begin() + allocate_idx);

		if (has_left)
		{
			it = contiguous_map.insert(it, left_entry);
			++it;
			/*
			if (allocate_pa - start_pa > 32) {
				it = contiguous_map.insert(it, left_entry);
				++it;
			}
			else 
			{
				for (UInt64 pa = start_pa; pa < allocate_pa; pa = pa + 1) {
					small_map.emplace_back(pa);
				}
			}
			*/
		}

		if (has_right)
		{
			contiguous_map.insert(it, right_entry);
			/*
			if (final_pa - allocate_pa > 32)
				contiguous_map.insert(it, right_entry);
			else 
			{
				for (UInt64 pa = allocate_pa + 1; pa < final_pa; pa = pa + 1) {
					small_map.emplace_back(pa);
				}

			}
			*/
		}
	}
	else 
	{
#ifdef DEBUG_CA
		log_file << "[CA Paging] Fail CA-paging " << std::endl;
		log_file << "[CA Paging] Try allocate with PA: " << allocate_pa << std::endl;
		log_file << std::endl;
#endif
		 if (small_map.empty()) {
			const auto& entry = contiguous_map[next_fit_idx];
			UInt64 start_pa = std::get<0>(entry);
			UInt64 final_pa = std::get<1>(entry);
			allocate_pa = start_pa;

			std::tuple<UInt64, UInt64> right_entry;
			auto it = contiguous_map.erase(contiguous_map.begin() + next_fit_idx);

			right_entry = std::make_tuple(allocate_pa + 1, final_pa);
			contiguous_map.insert(it, right_entry);
			/*
			if (allocate_pa - start_pa > 32) {
				right_entry = std::make_tuple(allocate_pa + 1, final_pa);
				contiguous_map.insert(it, right_entry);
			}
			else {
				for (UInt64 pa = allocate_pa + 1; pa < final_pa + 1; pa = pa + 1)
					small_map.emplace_back(pa);
			}
			*/
			return allocate_pa;
		}

		allocate_pa = std::get<0>(small_map[0]);
		small_map.erase(small_map.begin());
	}

#ifdef DEBUG_CA
	log_file << "[CA Paging] Allocate with PA: " << allocate_pa << std::endl;
	log_file << std::endl;
#endif
	return allocate_pa;
}

std::pair<UInt64, UInt64> ContiguousAwareAllocator::allocate(UInt64 size, UInt64 address, UInt64 core_id, bool is_pagetable_allocation)
{
	UInt64 allocate_pa;
	allocate_pa = std::get<0>(small_map[0]);
	small_map.erase(small_map.begin());

	return std::make_pair(allocate_pa, 12);
}

std::vector<Range> ContiguousAwareAllocator::allocate_ranges(IntPtr start_va, IntPtr end_va, int app_id)
{
	std::vector<Range> ranges;
	return ranges;
}


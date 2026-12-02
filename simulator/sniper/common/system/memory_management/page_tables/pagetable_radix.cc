#include "pagetable_radix.h"
#include "pagetable.h"
#include "simulator.h"
#include "physical_memory_allocator.h"
#include "mimicos.h"

// TODO[ABC_mTHP]
#include <cmath>
// TODO[ABC_abcoalescing]
#include <random>
#include <functional> 
#include <algorithm>

// #define DEBUG (1)

namespace ParametricDramDirectoryMSI
{

	/**
	 * @brief Constructor for the PageTableRadix class.
	 *
	 * @param core_id The core ID.
	 * @param name The name of the page table.
	 * @param page_sizes The number of page sizes.
	 * @param page_size_list The list of page sizes.
	 * @param levels The number of levels in the page table.
	 * @param frame_size The size of each frame.
	 * @param _pwc Pointer to the Page Walk Cache (PWC).
	 * @param is_guest Boolean indicating if this is a guest page table.
	 */

	// TODO[ABC_tlb_coalescing] : includ the page size of tlb_coalescing
	// TODO[ABC_reordfing] : include reordering info
	// TODO[ABC_block_coalescing] : include the page size of block_coalescing
	// TODO[ABC_sm_rg] : # of reordering bits
	// TODO[ABC_ablock_coalescing] : include abcoalescing info
	// TODO[ABC] : PTE INCREASE
	PageTableRadix::PageTableRadix(int core_id, String name, String type, int page_sizes, int *page_size_list, int levels, int frame_size, bool is_guest, bool use_hugepage, bool use_coalescing, int coalescing_factor, int tlb_coalescing_factor, bool use_reordering, bool use_bcoalescing, int use_abcoalescing, int ro_bits, bool use_pte_increase, bool use_agile, bool use_coalescing_access, bool use_packing_access)
		: PageTable(core_id, name, type, page_sizes, page_size_list, is_guest),
		  m_frame_size(frame_size),
		  levels(levels),
		  use_hugepage(use_hugepage),
		  use_coalescing(use_coalescing),
		  coalescing_factor(coalescing_factor),
		  tlb_coalescing_factor(tlb_coalescing_factor),
		  use_reordering(use_reordering),
		  use_bcoalescing(use_bcoalescing),
		  use_abcoalescing(use_abcoalescing),
		  ro_bits(ro_bits),
		  use_pte_increase(use_pte_increase),
		  use_agile(use_agile),
		  use_coalescing_access(use_coalescing_access),
		  use_packing_access(use_packing_access)
	{
		if (use_reordering) {
			if (8 * coalescing_factor > 512) {
				sm_factor = ro_bits;
				is_merge = false;
			}
			else {
				sm_factor = ( 512 / (8 * coalescing_factor) < ro_bits) ?
					ro_bits / (512 / (8 * coalescing_factor)) :
					(512 / (8 * coalescing_factor)) / ro_bits;
				is_merge = ( 512 / (8 * coalescing_factor) < ro_bits) ?
					false : true;
			}
		}

		// TODO[ABC_coalescing_access]
		if (use_reordering) {
			if(!(use_coalescing_access || use_packing_access)) {
				use_coalescing_access = true;
				use_packing_access = true;
			}
		}

		if (coalescing_factor < tlb_coalescing_factor)
			tlb_coalescing_factor = coalescing_factor;

		log_file = std::ofstream();
		log_file_name = std::string(name.c_str()) + ".pagetable.log." + std::to_string(core_id);
		log_file_name = std::string(Sim()->getConfig()->getOutputDirectory().c_str()) + "/" + log_file_name;
		log_file.open(log_file_name.c_str());

		log_file << "[Page Table] Creating Radix-based page table" << std::endl;
		// TODO[ABC_tlb_coalescing]
		log_file << "[Page Table] use coalescing: " << use_coalescing << std::endl;
		log_file << "[Page Table] use reordering: " << use_reordering << std::endl;
		log_file << "[Page Table] use bcoalescing: " << use_bcoalescing << std::endl;
		log_file << "[Page Table] use abcoalescing: " << use_abcoalescing << std::endl;
		log_file << "[Page Table] use coalescing factor: " << coalescing_factor << std::endl;
		log_file << "[Page Table] use tlb coalescing factor: " << tlb_coalescing_factor << std::endl;
		log_file << "[Page Table] use ro_bits: " << ro_bits << std::endl;
		log_file << "[Page Table] use sm_factor: " << sm_factor << std::endl;
		log_file << "[Page Table] use pte_increase: " << use_pte_increase << std::endl;
		bzero(&stats, sizeof(stats));

		registerStatsMetric(name, core_id, "page_faults", &stats.page_faults);
		registerStatsMetric(name, core_id, "page_table_walks", &stats.page_table_walks);
		registerStatsMetric(name, core_id, "ptw_num_cache_accesses", &stats.ptw_num_cache_accesses);
		registerStatsMetric(name, core_id, "pf_num_cache_accesses", &stats.pf_num_cache_accesses);
		registerStatsMetric(name, core_id, "allocated_frames", &stats.allocated_frames);

		stats.page_size_discovery = new UInt64[m_page_sizes];
		// TODO[ABC_tlb_coalescing]
		stats.coalescing_page_size_discovery = new UInt64[m_page_sizes];
		// TODO[ABC_reordering]
		stats.reordering_page_size_discovery = new UInt64[m_page_sizes];

		// TODO[ABC_tlb_coalescing]
		stats.num_page_size = new UInt64[m_page_sizes];
		stats.num_coalescing_page_size = new UInt64[m_page_sizes];
		// TODO[ABC_reordering]
		stats.num_reordering_page_size = new UInt64[m_page_sizes];

		for (int i = 0; i < m_page_sizes; i++)
		{
			stats.page_size_discovery[i] = 0;
			registerStatsMetric(name, core_id, "page_size_discovery_" + itostr(i), &stats.page_size_discovery[i]);
			// TODO[ABC_tlb_coalescing]
			stats.coalescing_page_size_discovery[i] = 0;
			registerStatsMetric(name, core_id, "coalescing_page_size_discovery_" + itostr(i), &stats.coalescing_page_size_discovery[i]);
			// TODO[ABC_reordering]
			stats.reordering_page_size_discovery[i] = 0;
			registerStatsMetric(name, core_id, "reordering_page_size_discovery_" + itostr(i), &stats.reordering_page_size_discovery[i]);
			
			// TODO[ABC_tlb_coalescing]
			stats.num_page_size[i] = 0;
			registerStatsMetric(name, core_id, "num_page_size_" + itostr(i), &stats.num_page_size[i]);
			stats.num_coalescing_page_size[i] = 0;
			registerStatsMetric(name, core_id, "num_coalescing_page_size_" + itostr(i), &stats.num_coalescing_page_size[i]);
			// TODO[ABC_reordering]
			stats.num_reordering_page_size[i] = 0;
			registerStatsMetric(name, core_id, "num_reordering_page_size_" + itostr(i), &stats.num_reordering_page_size[i]);
		}

		root = (PTFrame *)malloc(sizeof(PTFrame));
		root->entries = (PTEntry *)malloc(sizeof(PTEntry) * m_frame_size);

		// @hsongara: Get the OS object
		MimicOS* os;
		if (is_guest)
			os = Sim()->getMimicOS_VM();
		else
			os = Sim()->getMimicOS();

		root->emulated_ppn = os->getMemoryAllocator()->handle_page_table_allocations(4096);
#ifdef DEBUG
		log_file << "Root frame: " << root << std::endl;
#endif

		for (int i = 0; i < m_frame_size; i++)
		{
			root->entries[i].is_pte = false;
			root->entries[i].data.next_level = NULL;

			// TODO[ABC_reordering]
			for (int j = 0; j < 64; j++)
				root->entries[i].is_pt_reordering[j] = false;
		}
	}

	/**
	 * @brief Initializes a page table walk for a given address.
	 *
	 * @param address The virtual address to walk.
	 * @param count Boolean indicating if the walk should be counted in the statistics.
	 * @param is_prefetch Boolean indicating if this is a prefetch operation.
	 * @return PTWResult The result of the page table walk.
	 */

	PTWResult PageTableRadix::initializeWalk(IntPtr address, bool count, bool is_prefetch, bool restart_walk_after_fault)
	{

#ifdef DEBUG
		log_file << std::endl;
		log_file << "[RADIX] --------------------------------------------" << std::endl;
		log_file << "[RADIX] RADIX is coming.. with address " << address << std::endl;
#endif

		if (count)
			stats.page_table_walks++;

		// @hsongara: Get the OS object
		MimicOS* os;
		if (is_guest)
			os = Sim()->getMimicOS_VM();
		else
			os = Sim()->getMimicOS();

		bool is_pagefault = false;
		AllocatedPage page_fault_result; // Stores the result of the page fault handling IF a page fault occurs

		accessedAddresses visited_pts; // In cases of page faults, we replay the walk but we DO NOT RESET the visited_pts as the
									   // execution time will be dominated by the page fault latency anyways

		// Time --------------------------------------------------------------------------------------------------->
		// L2 TLB Miss -> initializeWalk -> handlePageFault() -> restart_walk (label) -> return PTW Result

	restart_walk: // Get the 9 MSB of the address

		IntPtr offset = (address >> 39) & 0x1FF;
		IntPtr origin_offset = offset;
		IntPtr origin_cg_offset = 0;
		IntPtr cg_offset = 0;
		// TODO[ABC_coalescing_access]
		IntPtr fake_offset = 0;

		// Start the walk from the root
		PTFrame *current_frame = root;

		// TODO[ABC_reordering] : store page table reordering
		IntPtr previous_offset = static_cast<IntPtr>(-1);
		PTFrame *previous_frame = NULL;
		int split_factor = 0;

#ifdef DEBUG
		log_file << "[RADIX] Accessing PT address: " << address << " at level: " << levels << " with offset: " << offset << std::endl;
#endif

		IntPtr ppn_result;
		IntPtr page_size_result;

		int counter = 0; // Stores the depth of the pointer-chasing
		int i = 0;		 // Stores the page table id

		int level = levels;
		SubsecondTime pwc_latency = SubsecondTime::Zero();

		while (level > 0)
		{
			offset = (address >> (48 - 9 * (levels - level + 1))) & 0x1FF;
			origin_offset = offset;
			origin_cg_offset = 0;
			cg_offset = 0;
			
			// TODO[ABC_reordering] : check pt reordering bit
			if ((previous_offset != static_cast<IntPtr>(-1)) && previous_frame) 
				split_factor = check_rb(previous_frame, previous_offset, offset);

			// TODO[ABC_reordering] : calculate access offset
			// packing access
			if (split_factor != 0) {
				// Calculate New Offset
				// 		9 - 3 - log2_coalescing_factor | 3bit | log2_coalescing_factor
				// origin_offet = rg_index | cg_index  | cg_offset
				// new_offset   = rg_index | cg_offset | cg_index  (reordering)
				// new_offset   = rg_index | 0         | cg_index  (block coalescing)
				int sm_coalescing_factor = is_merge ? coalescing_factor : min(64, coalescing_factor) / sm_factor * split_factor;
				int log2_sm_coalescing_factor = log2(sm_coalescing_factor);
				IntPtr rg_index = (offset >> (3 + log2_sm_coalescing_factor));
				IntPtr cg_index = (offset >> log2_sm_coalescing_factor) & 0x7;
				cg_offset = offset & ((1 << log2_sm_coalescing_factor) -1);

				origin_cg_offset = cg_offset;
				// TODO[ABC_block_coalescing] : calculate access offset
				if (use_bcoalescing) {
					// TODO[ABC_ablock_coalescing] : conflict miss aware bcoalescing
					if (use_abcoalescing == 0) 
						cg_offset = 0;
					else if (use_abcoalescing == 1) // ALL
						cg_offset = (previous_offset / sm_coalescing_factor + previous_offset + rg_index) % sm_coalescing_factor;
					else if (use_abcoalescing == 2) // RG INDEX
						cg_offset = (rg_index) % sm_coalescing_factor;
					else if (use_abcoalescing == 3) // LOW PMD
						cg_offset = (previous_offset) % sm_coalescing_factor;
					else if (use_abcoalescing == 4) // HIGH PMD
						cg_offset = (previous_offset / sm_coalescing_factor) % sm_coalescing_factor;
					// Hashing
					else if (use_abcoalescing == 5) {
						IntPtr key = (address >> (48 - 9 * (levels - level + 1)));
						key ^= key >> 33;
						key *= 0xcd;
						key ^= key >> 33;
						key *= 0x3;
						key ^= key >> 33;
						IntPtr hash_value = key ^ 5489;
						cg_offset = hash_value % sm_coalescing_factor;
					}
					// Random
					else if (use_abcoalescing == 6) {
						IntPtr key = (address >> (48 - 9 * (levels - level))) >> (3 + log2_sm_coalescing_factor);
						std::mt19937 mt(key); 
						cg_offset = mt() % sm_coalescing_factor;
					}
					else 
						cg_offset = 0;
				}

				offset = (rg_index << (3 + log2_sm_coalescing_factor)) | (cg_offset << (3)) | (cg_index);
#ifdef DEBUG
				log_file << "[RADIX] Accessing PT address by reordering: " << current_frame << " at level: " << level << " with offset: " << offset << " and origin offset " << origin_offset << std::endl;
				log_file << "[RADIX] Accessing PT address by reordering split factor : " << split_factor << std::endl;
#endif
				split_factor = 0;
			}
			// TODO[ABC_coalescing_access] : coalescing access
			else if ((level == 1) && (coalescing_factor > 8) && (use_coalescing_access) && (current_frame->entries[offset].is_pte && current_frame->entries[offset].data.translation.valid)) { 
				int sm_coalescing_factor = coalescing_factor;
				int log2_sm_coalescing_factor = log2(sm_coalescing_factor);
				IntPtr rg_index = (offset >> (3 + log2_sm_coalescing_factor));
				IntPtr cg_index = (offset >> log2_sm_coalescing_factor) & 0x7;
				cg_offset = offset & ((1 << log2_sm_coalescing_factor) -1);
				origin_cg_offset = cg_offset;
				
				IntPtr cb_index  = (cg_offset >> 3);
				IntPtr cb_offset = (cg_offset >> ((1 << 3) - 1));

				if (use_abcoalescing == 0) 
					cb_index = 0;
				else if (use_abcoalescing == 1) {// CG INDEX RG INDEX LOW PMB HIGH PMB
					cb_index = ((cg_index) % (sm_coalescing_factor >> 3) + (rg_index) % (sm_coalescing_factor >> 3) 
						+ (previous_offset) % (sm_coalescing_factor >> 3) + (previous_offset / (sm_coalescing_factor >> 3)) % (sm_coalescing_factor >> 3)) % (sm_coalescing_factor >> 3);
				}
				else 
					cb_index = 0;

				cg_offset = (cb_index << 3 | 0);

				if (current_frame->entries[offset].data.translation.is_coalescing) {
					fake_offset = offset;
					offset = (rg_index << (3 + log2_sm_coalescing_factor)) | (cg_index << (log2_sm_coalescing_factor)) | (cg_offset);
				}
				else {
					fake_offset = (rg_index << (3 + log2_sm_coalescing_factor)) | (cg_index << (log2_sm_coalescing_factor)) | (cg_offset);
					offset = offset;
				}

				// insert fake request
				visited_pts.push_back(std::make_tuple(-1, counter, (IntPtr)(current_frame->emulated_ppn * 4096 + fake_offset * 8), current_frame->entries[fake_offset].is_pte && current_frame->entries[fake_offset].data.translation.valid));
			}

			// TODO[ABC] : PTE INCREASE
			if ((use_pte_increase) && (level == 1)) {
				int log2_coalescing_factor = log2(coalescing_factor);
				// offset = (offset >> log2_coalescing_factor) << log2_coalescing_factor;
				offset = ((offset >> log2_coalescing_factor) << log2_coalescing_factor) + (previous_offset) % coalescing_factor;
			}

#ifdef DEBUG
			log_file << "[RADIX] Accessing PT address: " << current_frame << " at level: " << level << " with offset: " << offset << std::endl;
#endif
			// TODO[ABC] : TEST
			// if (level == 1)
			visited_pts.push_back(std::make_tuple(i, counter, (IntPtr)(current_frame->emulated_ppn * 4096 + offset * 8), current_frame->entries[offset].is_pte && current_frame->entries[offset].data.translation.valid));

#ifdef DEBUG
			log_file << "[RADIX] Pushed in visited: " << i << " " << counter << " " << (IntPtr)(current_frame->emulated_ppn * 4096 + offset * 8) << " " << (current_frame->entries[offset].is_pte && current_frame->entries[offset].data.translation.valid) << std::endl;
#endif
			// TODO[ABC] : PTE INCREASE
			/*
			if ((use_pte_increase) && (level == 1)) {
				int log2_coalescing_factor = log2(coalescing_factor);
				offset = offset - (previous_offset) % coalescing_factor;
			}
			*/

			if (current_frame->entries[offset].is_pte)
			{

				// The entry is not valid, we need to handle a page fault
				if (current_frame->entries[offset].data.translation.valid == false)
				{
					if (restart_walk_after_fault)
						os->handle_page_fault(address, core_id, getMaxLevel());

					is_pagefault = true;

					stats.page_faults++;
#ifdef DEBUG
					log_file << "[PAGE FAULT RESOLVED] for address: " << address << std::endl;
					log_file << std::endl;
#endif
					if (restart_walk_after_fault)
						goto restart_walk;
					else
						return PTWResult(page_size_result, visited_pts, ppn_result, pwc_latency, is_pagefault);
				}
				// We found the entry, we can return the result

				if (count) {
					stats.page_size_discovery[level - 1]++;
					// TODO[ABC_tlb_coalescing]
					if ((current_frame->entries[offset].data.translation.is_coalescing) & !(current_frame->entries[offset].data.translation.is_pt_reordering))
						stats.coalescing_page_size_discovery[level - 1]++;
					// TODO[ABC_reordering]
					if (current_frame->entries[offset].data.translation.is_pt_reordering)
						stats.reordering_page_size_discovery[level - 1]++;
				}
#ifdef DEBUG
				log_file << "[RADIX] Found translation for address: " << address << " with ppn: " << current_frame->entries[offset].data.translation.ppn << " at level: " << level << " with page size: " << m_page_size_list[level - 1] << std::endl;
#endif
				// @kanellok: Be careful with the return values -> always return PPN_RESULT at page size granularity
				ppn_result = current_frame->entries[offset].data.translation.ppn;
				page_size_result = m_page_size_list[level - 1]; // If we hit at level 1 (last one), we return the page_size[1-1] = page_size[0] = 4KB

				// TODO[ABC] : PTE INCREASE
				if ((use_pte_increase) && (level == 1)) {
					// ppn_result = ppn_result + origin_offset % coalescing_factor;
					ppn_result = ppn_result + origin_offset % coalescing_factor - (previous_offset) % coalescing_factor;
				}

				// TODO[ABC_abcoalescing] : calcualte original offset's ppn
				if (use_bcoalescing & current_frame->entries[offset].data.translation.is_pt_reordering) {
					// TODO[ABC_HP] : HP + Cache coalescing
					if (page_size_result != 12)
						ppn_result = ppn_result + (origin_cg_offset - cg_offset) * (512);
					else
						ppn_result = ppn_result + (origin_cg_offset - cg_offset);
				}

				if ((!use_hugepage) & (page_size_result == 21)) {
					page_size_result = 12;
					IntPtr huge_offset = (address >> (48 - 9 * (levels - level + 2))) & 0x1FF;
					ppn_result = ppn_result + huge_offset;
				}
				else {
					// TODO[ABC_tlb_coalescing] : calculate page_size_result;
					// TODO[ABC_tlb_coalescing] : only operate only tlb_coalescing_factor <= coalescing_factor
					if (use_coalescing & current_frame->entries[offset].data.translation.is_coalescing) {
						// TODO[ABC_HP] : HP + Cache coalescing
						page_size_result = page_size_result + log2(tlb_coalescing_factor);
						if (page_size_result > 21) {
							ppn_result = (ppn_result / (coalescing_factor * 512)) * (coalescing_factor * 512)
								+ ((origin_offset % coalescing_factor) / tlb_coalescing_factor) * (tlb_coalescing_factor * 512);
						}
						else {
							ppn_result = (ppn_result / coalescing_factor) * coalescing_factor 
								+ ((origin_offset % coalescing_factor) / tlb_coalescing_factor) * tlb_coalescing_factor;
						}
#ifdef DEBUG
						log_file << "[RADIX] Found coalescing translation for address: " << address << " with ppn: " << ppn_result << " at level: " << level << " with page size: " << page_size_result << std::endl;
#endif
					}
				}
				
				break;
			}
			else
			{
#ifdef DEBUG
				log_file << "[RADIX] Moving to the next level" << std::endl;
#endif
				// The entry was a pointer to the next level of the page table
				// We need to chase the pointer -> if the next level is NULL, we need to handle a page fault
				if (current_frame->entries[offset].data.next_level == NULL)
				{
#ifdef DEBUG
					log_file << "[RADIX] Next level is NULL, we need to allocate a new frame" << std::endl;
#endif
					if (restart_walk_after_fault)
						os->handle_page_fault(address, core_id, getMaxLevel());

					stats.page_faults++;
					is_pagefault = true;

#ifdef DEBUG
					log_file << "[RADIX] Page fault resolved for address: " << address << std::endl;
					log_file << "[RADIX] Restarting the walk" << std::endl;
#endif
					if (restart_walk_after_fault)
						goto restart_walk;
					else
						return PTWResult(page_size_result, visited_pts, ppn_result, pwc_latency, is_pagefault);
				}
				else
				{
					// TODO[ABC_reordering] : store previous info
					previous_frame = current_frame;
					previous_offset = offset;

					current_frame = current_frame->entries[offset].data.next_level;
				}
			}

			// Move to the next level
			// 4->3->2->1
			level--;
			counter++;
		}

#ifdef DEBUG
		log_file << "[RADIX] Finished walk for address: " << address << std::endl;
		log_file << "[RADIX] Final physical page number: " << ppn_result << std::endl;
		log_file << "[RADIX] Final page size: " << page_size_result << std::endl;
		log_file << "[RADIX] --------------------------------------------" << std::endl;
#endif

		return PTWResult(page_size_result, visited_pts, ppn_result, pwc_latency, is_pagefault);
	}
	
	// TODO[ABC_agile_tlb] : get ptw result in same cache block, Only use without Huge Page
	FreePTWResults PageTableRadix::initializeFreeWalk(IntPtr address, bool count, bool is_prefetch, bool restart_walk)
	{

#ifdef DEBUG
		log_file << std::endl;
		log_file << "[RADIX] --------------------------------------------" << std::endl;
		log_file << "[RADIX] RADIX is coming.. with address " << address << std::endl;
#endif

		FreePTWResults results;
		int sm_coalescing_factor;
		if (count)
			stats.page_table_walks++;

		accessedAddresses visited_pts; // In cases of page faults, we replay the walk but we DO NOT RESET the visited_pts as the
									   // execution time will be dominated by the page fault latency anyways

		// Time --------------------------------------------------------------------------------------------------->
		// L2 TLB Miss -> initializeWalk -> handlePageFault() -> restart_walk (label) -> return PTW Result

		IntPtr offset = (address >> 39) & 0x1FF;
		IntPtr origin_offset = offset;
		IntPtr origin_cg_offset = 0;
		IntPtr cg_offset = 0;

		// Start the walk from the root
		PTFrame *current_frame = root;

		// TODO[ABC_reordering] : store page table reordering
		IntPtr previous_offset = static_cast<IntPtr>(-1);
		PTFrame *previous_frame = NULL;
		int split_factor = 0;

#ifdef DEBUG
		log_file << "[RADIX] Accessing PT address: " << address << " at level: " << levels << " with offset: " << offset << std::endl;
#endif

		IntPtr ppn_result;
		IntPtr page_size_result;

		int counter = 0; // Stores the depth of the pointer-chasing
		int i = 0;		 // Stores the page table id

		int level = levels;

		while (level > 0)
		{
			offset = (address >> (48 - 9 * (levels - level + 1))) & 0x1FF;
			origin_offset = offset;
			origin_cg_offset = 0;
			cg_offset = 0;
			
			// TODO[ABC_reordering] : check pt reordering bit
			if ((previous_offset != static_cast<IntPtr>(-1)) && previous_frame) 
				split_factor = check_rb(previous_frame, previous_offset, offset);

			// TODO[ABC_reordering] : calculate access offset
			if (split_factor != 0) {
				// Calculate New Offset
				// 		9 - 3 - log2_coalescing_factor | 3bit | log2_coalescing_factor
				// origin_offet = rg_index | cg_index  | cg_offset
				// new_offset   = rg_index | cg_offset | cg_index  (reordering)
				// new_offset   = rg_index | 0         | cg_index  (block coalescing)
				sm_coalescing_factor = is_merge ? coalescing_factor : min(64, coalescing_factor) / sm_factor * split_factor;
				int log2_sm_coalescing_factor = log2(sm_coalescing_factor);
				IntPtr rg_index = (offset >> (3 + log2_sm_coalescing_factor));
				IntPtr cg_index = (offset >> log2_sm_coalescing_factor) & 0x7;
				cg_offset = offset & ((1 << log2_sm_coalescing_factor) -1);

				origin_cg_offset = cg_offset;
				// TODO[ABC_block_coalescing] : calculate access offset
				if (use_bcoalescing) {
					// TODO[ABC_ablock_coalescing] : conflict miss aware bcoalescing
					if (use_abcoalescing == 0) 
						cg_offset = 0;
					else if (use_abcoalescing == 1) // ALL
						cg_offset = (previous_offset / sm_coalescing_factor + previous_offset + rg_index) % sm_coalescing_factor;
					else if (use_abcoalescing == 2) // RG INDEX
						cg_offset = (rg_index) % sm_coalescing_factor;
					else if (use_abcoalescing == 3) // LOW PMD
						cg_offset = (previous_offset) % sm_coalescing_factor;
					else if (use_abcoalescing == 4) // HIGH PMD
						cg_offset = (previous_offset / sm_coalescing_factor) % sm_coalescing_factor;
					// Hashing
					else if (use_abcoalescing == 5) {
						IntPtr key = (address >> (48 - 9 * (levels - level + 1)));
						key ^= key >> 33;
						key *= 0xcd;
						key ^= key >> 33;
						key *= 0x3;
						key ^= key >> 33;
						IntPtr hash_value = key ^ 5489;
						cg_offset = hash_value % sm_coalescing_factor;
					}
					// Random
					else if (use_abcoalescing == 6) {
						IntPtr key = (address >> (48 - 9 * (levels - level))) >> (3 + log2_sm_coalescing_factor);
						std::mt19937 mt(key); 
						cg_offset = mt() % sm_coalescing_factor;
					}
					else 
						cg_offset = 0;
				}
				offset = (rg_index << (3 + log2_sm_coalescing_factor)) | (cg_offset << (3)) | (cg_index);
				split_factor = 0;
			}

			visited_pts.push_back(std::make_tuple(i, counter, (IntPtr)(current_frame->emulated_ppn * 4096 + offset * 8), current_frame->entries[offset].is_pte && current_frame->entries[offset].data.translation.valid));

			if (current_frame->entries[offset].is_pte)
			{
				int start_distance = offset % 8;
				IntPtr start_offset = offset - start_distance;
				for (int distance = 0; distance < 8; distance++) {
					int free_distance = distance - start_distance;
					IntPtr now_offset = start_offset + static_cast<intptr_t>(distance);
					IntPtr vpn_result; 
					if (current_frame->entries[now_offset].data.translation.valid == false)
						continue;

					if (count) {
						stats.page_size_discovery[level - 1]++;
						// TODO[ABC_tlb_coalescing]
						if (current_frame->entries[now_offset].data.translation.is_coalescing)
							stats.coalescing_page_size_discovery[level - 1]++;
						// TODO[ABC_reordering]
						if (current_frame->entries[now_offset].data.translation.is_pt_reordering)
							stats.reordering_page_size_discovery[level - 1]++;
					}
					
					page_size_result = m_page_size_list[level - 1]; 
					ppn_result = current_frame->entries[now_offset].data.translation.ppn;
					vpn_result = (address >> 12) + static_cast<intptr_t>(free_distance); 

					// TODO[ABC_bcoalescing] : calcualte original offset's ppn
					// TODO[ABC_abcoalescing] : calcualte original offset's ppn
					if (use_bcoalescing & current_frame->entries[now_offset].data.translation.is_pt_reordering) {
						ppn_result = ppn_result + origin_cg_offset - cg_offset;
						vpn_result = is_merge ? (address >> 12) + static_cast<intptr_t>(free_distance) * coalescing_factor : (address >> 12) + static_cast<intptr_t>(free_distance) * sm_coalescing_factor; 
					}

					// TODO[ABC_tlb_coalescing] : calculate page_size_result;
					if ((use_coalescing || use_agile) & current_frame->entries[now_offset].data.translation.is_coalescing) {
						page_size_result = page_size_result + log2(coalescing_factor);
						ppn_result = (ppn_result / coalescing_factor) * coalescing_factor;
						vpn_result = (vpn_result / coalescing_factor) * coalescing_factor;
					 }
					 
					vpn_result = vpn_result << 12;
					FreePTWResult result(page_size_result, vpn_result, ppn_result, free_distance);
					results.push_back(result);
				}
				break;
			}
			else
			{
				if (current_frame->entries[offset].data.next_level == NULL)
				{
					return results;
				}
				else
				{
					// TODO[ABC_reordering] : store previous info
					previous_frame = current_frame;
					previous_offset = offset;

					current_frame = current_frame->entries[offset].data.next_level;
				}
			}

			level--;
			counter++;
		}

		return results;
	}


	int PageTableRadix::updatePageTableFrames(IntPtr address, IntPtr core_id, IntPtr ppn, int page_size, std::vector<UInt64> frames)
	{
// #ifdef DEBUG
// 		log_file << "[RADIX] I was provided with the following frames: " << std::endl;
// 		for (int i = 0; i < frames.size(); i++)
// 		{
// 			log_file << "[RADIX] Frame: " << frames[i] << std::endl;
// 		}
// #endif
		PTFrame *current_frame = root;
		PTFrame *previous_frame = NULL;

		IntPtr offset = (address >> 39) & 0x1FF;
		IntPtr previous_offset = static_cast<IntPtr>(-1);

		int level = levels;
		int counter = 0;

#ifdef DEBUG
		log_file << std::endl;
		log_file << "[RADIX] Updating page table frames for address: " << address << " with ppn: " << ppn << " and page size: " << page_size << std::endl;
#endif

		accessedAddresses pagefault_addresses;

		// Walk the page table to the last level and update the page table frames which are not yet allocated
		int frames_used = 0;

		while (level > 0)
		{
			offset = (address >> (48 - 9 * (levels - level + 1))) & 0x1FF;

			// Move to the next level of the page table

#ifdef DEBUG
			log_file << "[RADIX] Accessing: " << current_frame << " at level: " << level << " with offset: " << offset << std::endl;
#endif

			if (current_frame == NULL)
			{
#ifdef DEBUG
				log_file << "[RADIX] Current frame is NULL, we need to allocate a new frame" << std::endl;

#endif

				PTFrame *new_pt_frame = new PTFrame;
				stats.allocated_frames++;

				new_pt_frame->entries = new PTEntry[m_frame_size];
				new_pt_frame->emulated_ppn = frames[frames_used];
				frames_used++;
				current_frame = new_pt_frame;
#ifdef DEBUG
				log_file << "[RADIX] New frame allocated: " << current_frame << " with ppn: " << frames[counter] << std::endl;
				log_file << "[RADIX] Previous frame: " << previous_frame << " at offset " << previous_offset << " is updated with the new frame: " << current_frame << std::endl;

#endif
				previous_frame->entries[previous_offset].data.next_level = current_frame;

				bool is_pte = level == 1 ? true : false;
				for (int i = 0; i < m_frame_size; i++)
				{

					new_pt_frame->entries[i].is_pte = is_pte;
					new_pt_frame->entries[i].data.next_level = NULL;
					
					// TODO[ABC_reordering]
					for (int j = 0; j < 64; j++)
						new_pt_frame->entries[i].is_pt_reordering[j] = false;
				}
			}
			else
			{

				// Allocate a new page table
				// TODO[ABC_mTHP] : 2MB page without huge page
				if (page_size == 21 && level == 2 && coalescing_factor != 512)
				{
#ifdef DEBUG
					log_file << "[RADIX] Let's update the PTE: " << current_frame << " with ppn: " << ppn << " at level: " << level << " with page size: " << page_size << std::endl;
#endif
					// TODO[ABC_tlb_coalescing]
					stats.num_page_size[level - 1]++;

					current_frame->entries[offset].data.translation.valid = true;
					current_frame->entries[offset].data.translation.ppn = ppn;
					current_frame->entries[offset].is_pte = true;

					// TODO[ABC_mTHP]
					current_frame->entries[offset].data.translation.is_coalescing = false;
					// TODO[ABC_reordering]
					current_frame->entries[offset].data.translation.is_pt_reordering = false;
					for( int j = 0; j < 64; j++)
						current_frame->entries[offset].is_pt_reordering[j] = false;
					break;
				}
				// TODO[ABC_HP] : HP + Cache coalescing
				else if (page_size > 21 && level == 2)
				{

#ifdef DEBUG
					log_file << "[RADIX] Let's update the PTE (mTHP): " << current_frame << " with ppn: " << ppn << " at level: " << level << " with page size: " << page_size << " with coalescing factor: " << coalescing_factor << std::endl;
#endif
					// TODO[ABC_mTHP]
					// Set is coalescing bit in PTEntry
					// Set page in coalescing page
					int log2_mthp_size = page_size - 21;
					int mthp_size = pow(2, log2_mthp_size);
					// TODO[ABC_HP] : HP + Cache coalescing
					IntPtr hp_size = 512;

					IntPtr start_offset = (offset / mthp_size) * mthp_size;
					IntPtr start_ppn = ppn;
					for(int index = 0; index < mthp_size; index++) {
						IntPtr now_offset = start_offset + index;
						// TODO[ABC_HP] : HP + Cache coalescing
						IntPtr now_ppn = start_ppn + index * hp_size;
						
						// TODO[ABC_tlb_coalescing]
						if(!current_frame->entries[now_offset].data.translation.valid)
							stats.num_page_size[level - 1]++;

						current_frame->entries[now_offset].data.translation.valid = true;
						current_frame->entries[now_offset].data.translation.ppn = now_ppn;
						current_frame->entries[now_offset].is_pte = true;

						current_frame->entries[now_offset].data.translation.is_coalescing = false;
						// TODO[ABC_reordering]
						current_frame->entries[now_offset].data.translation.is_pt_reordering = false;
						for( int j = 0; j < 64; j++)
							current_frame->entries[offset].is_pt_reordering[j] = false;
					}

					// TODO[ABC_tlb_coalescing] : check coalescing
					if(!(use_coalescing || use_reordering))
						break;
					
					// TODO[ABC_tlb_coalescing] : do coalescing in cg size step
					for(int index = 0; index < mthp_size; index = index + coalescing_factor) {
						IntPtr now_offset = start_offset + index;
						// TODO[ABC_HP] : HP + Cache coalescing
						bool can_coalescing = check_coalescing(current_frame, now_offset, hp_size);    
						if (can_coalescing)
							do_coalescing(current_frame, now_offset, level);
					}

					// TODO[ABC_reordering] : check reordering
					if(!use_reordering)
						break;
					
					// TODO[ABC_sm_rg] : do reordering in rg size step
					int index_step = coalescing_factor * 8;
					for(int index = 0; index < mthp_size; index = index + index_step) {
						IntPtr now_offset = start_offset + index;
						bool can_reordering = sm_check_reordering(current_frame, now_offset);    
						if (can_reordering)
							sm_do_reordering(current_frame, previous_frame, now_offset, previous_offset, level);
					}

					break;
				}
				// TODO[ABC_mTHP] : Check block_coalescing bit 
				else if (page_size > 12 && level == 1)
				{

#ifdef DEBUG
					log_file << "[RADIX] Let's update the PTE (mTHP): " << current_frame << " with ppn: " << ppn << " at level: " << level << " with page size: " << page_size << " with coalescing factor: " << coalescing_factor << std::endl;
#endif
					// TODO[ABC_mTHP]
					// Set is coalescing bit in PTEntry
					// Set page in coalescing page
					int log2_mthp_size = page_size - 12;
					int mthp_size = pow(2, log2_mthp_size);

					IntPtr start_offset = (offset / mthp_size) * mthp_size;
					IntPtr start_ppn = ppn;
					for(int index = 0; index < mthp_size; index++) {
						IntPtr now_offset = start_offset + index;
						IntPtr now_ppn = start_ppn + index;
						
						// TODO[ABC_tlb_coalescing]
						if(!current_frame->entries[now_offset].data.translation.valid)
							stats.num_page_size[level - 1]++;

						current_frame->entries[now_offset].data.translation.valid = true;
						current_frame->entries[now_offset].data.translation.ppn = now_ppn;

						current_frame->entries[now_offset].data.translation.is_coalescing = false;
						// TODO[ABC_reordering]
						current_frame->entries[now_offset].data.translation.is_pt_reordering = false;
						for( int j = 0; j < 64; j++)
							current_frame->entries[offset].is_pt_reordering[j] = false;
#ifdef DEBUG
					log_file << "[RADIX] Let's update the PTE (mTHP): " << current_frame << " with ppn: " << now_ppn << " with offset: " << now_offset << std::endl;
#endif
					}

					// TODO[ABC_tlb_coalescing] : check coalescing
					if(!(use_coalescing || use_reordering))
						break;
					
					// TODO[ABC_tlb_coalescing] : do coalescing in cg size step
					for(int index = 0; index < mthp_size; index = index + coalescing_factor) {
						IntPtr now_offset = start_offset + index;
						bool can_coalescing = check_coalescing(current_frame, now_offset);    
						if (can_coalescing)
							do_coalescing(current_frame, now_offset, level);
					}

					// TODO[ABC_reordering] : check reordering
					if(!use_reordering)
						break;
					
					// TODO[ABC_sm_rg] : do reordering in rg size step
					int index_step = coalescing_factor * 8;
					for(int index = 0; index < mthp_size; index = index + index_step) {
						IntPtr now_offset = start_offset + index;
						bool can_reordering = sm_check_reordering(current_frame, now_offset);    
						if (can_reordering)
							sm_do_reordering(current_frame, previous_frame, now_offset, previous_offset, level);
					}

					break;
				}
				else if (page_size == 12 && level == 1)
				{

#ifdef DEBUG
					log_file << "[RADIX] Let's update the PTE: " << current_frame << " with ppn: " << ppn << " at level: " << level << " with page size: " << page_size << std::endl;
#endif
					// TODO[ABC_tlb_coalescing] : allocate 4kb page
					stats.num_page_size[level - 1]++;

					current_frame->entries[offset].data.translation.valid = true;
					current_frame->entries[offset].data.translation.ppn = ppn;
					// TODO[ABC_mTHP]
					current_frame->entries[offset].data.translation.is_coalescing = false;
					// TODO[ABC_reordering]
					current_frame->entries[offset].data.translation.is_pt_reordering = false;
					for( int j = 0; j < 64; j++)
						current_frame->entries[offset].is_pt_reordering[j] = false;
					
					// TODO[ABC_tlb_coalescing] : check coalescing
					if(!(use_coalescing || use_reordering))
						break;
					
					// TODO[ABC_tlb_coalescing] : do coalescing
					bool can_coalescing = check_coalescing(current_frame, offset);    
					if (can_coalescing)
						do_coalescing(current_frame, offset, level);
					
					// TODO[ABC_reordering] : check reordering
					if (!use_reordering)
						break;
					
					// TODO[ABC_reordering] : do reordering
					bool can_reordering = sm_check_reordering(current_frame, offset);    
					if (can_reordering)
						sm_do_reordering(current_frame, previous_frame, offset, previous_offset, level);
					
					break;
				}

				previous_frame = current_frame;
				current_frame = current_frame->entries[offset].data.next_level;
#ifdef DEBUG
				log_file << "[RADIX] Let's jump to the next level: " << current_frame << std::endl;
#endif
				previous_offset = offset;
				level--;
				counter++;
			}
		}
		return frames_used;
	}

	void PageTableRadix::deletePage(IntPtr address)
	{

#ifdef DEBUG
		log_file << "[RADIX] Deleting page that corresponds to address: " << address << std::endl;
#endif
		PTFrame *current_frame = root;
		IntPtr offset = (address >> 39) & 0x1FF;
		
		int level = levels;
		int counter = 0;

		// TODO[ABC_reordering] : need to consider reordering and coalescing when delete page 
		
		while (level > 0)
		{
			offset = (address >> (48 - 9 * (levels - level + 1))) & 0x1FF;


			if (current_frame->entries[offset].is_pte)
			{
#ifdef DEBUG
				log_file << "[RADIX] Found the PTE for address: " << address << " at level: " << level << " with offset: " << offset << std::endl;
#endif
				current_frame->entries[offset].data.translation.valid = false;
				current_frame->entries[offset].data.translation.ppn = -1;
				// TODO[ABC_mTHP]
				current_frame->entries[offset].data.translation.is_coalescing = false;
				// TODO[ABC_reordering]
				current_frame->entries[offset].data.translation.is_pt_reordering = false;
				break;
			}
			else
			{
				// Move to the next level of the page table
				current_frame = current_frame->entries[offset].data.next_level;
			}
			level--;
			counter++;
		}
	}

	/**
	 * @brief Allocates physical space for the page table.
	 *
	 * @param size The size of the physical space to allocate.
	 * @return IntPtr The physical address of the allocated space.
	 */
	IntPtr PageTableRadix::getPhysicalSpace(int size)
	{
		// We directly ask it from the VirtuOS
		MimicOS* os;
		if (is_guest)
			os = Sim()->getMimicOS_VM();
		else
			os = Sim()->getMimicOS();
		
		return os->getMemoryAllocator()->handle_page_table_allocations(size);
	}

	// TODO[ABC_tlb_coalescing]
	/**
	 * @brief Check whether this pte can use coalescing
	 *
	 * @param current_frame Page Table of pte
	 * @param offset Offset of pte
	 * @return Whether this pte can use coalescing
	 */
	// TODO[ABC_HP] : HP + Cache coalescing
	bool PageTableRadix::check_coalescing(PTFrame *current_frame, IntPtr offset, IntPtr page_size)
	{
#ifdef DEBUG
		log_file << "[RADIX] Let's check coalescing (coalescing) with offset: " << offset << " with coalescing factor: " << coalescing_factor << std::endl;
#endif
		IntPtr start_offset = (offset / coalescing_factor) * coalescing_factor;
		if (!current_frame->entries[start_offset].data.translation.valid)
			return false;
		IntPtr start_ppn = current_frame->entries[start_offset].data.translation.ppn;
		// Check PA aligned
		if (start_ppn % coalescing_factor != 0)
			return false;

		// Check PA contiguous
		for(int index = 0; index < coalescing_factor; index++) {
			IntPtr now_offset = start_offset + index;
			// TODO[ABC_HP] : HP + Cache coalescing
			IntPtr now_ppn = start_ppn + index * page_size;
			if (!current_frame->entries[now_offset].data.translation.valid)
				return false;
			if (current_frame->entries[now_offset].data.translation.ppn != now_ppn)
				return false;
		}
		return true;
	}

	// TODO[ABC_tlb_coalescing]
	/**
	 * @brief Do coalescing pte in coalescing group
	 *
	 * @param current_frame Page Table of pte
	 * @param offset Offset of pte
	 * @param level Page Table level
	 */
	void PageTableRadix::do_coalescing(PTFrame *current_frame, IntPtr offset, int level)
	{
		IntPtr start_offset = (offset / coalescing_factor) * coalescing_factor;
		for(int index = 0; index < coalescing_factor; index++) {
			IntPtr now_offset = start_offset + index;
			stats.num_coalescing_page_size[level -1]++;
			current_frame->entries[now_offset].data.translation.is_coalescing = true;
		}
#ifdef DEBUG
		log_file << "[RADIX] Let's update the PTE (coalescing): " << current_frame << " at level: " << level << " with offset " << offset << std::endl;
#endif
	}
	
	// TODO[ABC_reordering]
	/**
	 * @brief Check whether this pte can use reordering
	 *
	 * @param current_frame Page Table of pte
	 * @param offset Offset of pte
	 * @return Whether this pte can use reordering
	 */
	bool PageTableRadix::sm_check_reordering(PTFrame *current_frame, IntPtr offset)
	{
#ifdef DEBUG
		log_file << "[RADIX] Let's check reordering (reordering) with offset: " << offset << " with coalescing factor: " << coalescing_factor << std::endl;
#endif
		// TODO[ABC_sm_rg]
		int rg_size = is_merge ? coalescing_factor * sm_factor * 8 : min(64, coalescing_factor) / sm_factor * 8;
		IntPtr start_offset = (offset / rg_size) * rg_size;
		for(int index = 0; index < rg_size; index++) {
			IntPtr now_offset = start_offset + index;
			if (!current_frame->entries[now_offset].data.translation.valid)
				return false;
			if (!current_frame->entries[now_offset].data.translation.is_coalescing)
				return false;
		}
		return true;
	}
	
	// TODO[ABC_sm_rg]
	/**
	 * @brief Check whether this offset's reordering bit is set 
	 * 	  For split return split factor (the size of split coalescing factor)
	 *
	 * @param current_frame Page Table of pte
	 * @param offset Offset of pte
	 * @return Whether this pte can use reordering
	 */
	int PageTableRadix::check_rb(PTFrame *previous_frame, IntPtr previous_offset, IntPtr current_offset) {
		int count = 0;
		if (is_merge) {
			int sm_coalescing_factor = coalescing_factor * sm_factor;
			int log2_sm_coalescing_factor = log2(sm_coalescing_factor);
			IntPtr rg_index = (current_offset >> (3 + log2_sm_coalescing_factor)) & ((1 << (9 - log2_sm_coalescing_factor - 3)) -1);
			if(previous_frame->entries[previous_offset].is_pt_reordering[rg_index])
				count = 1;
		}
		else {
			for (int split_factor = 1; split_factor <= sm_factor; split_factor = split_factor * 2) {
				bool stop_loop = false;
				int sm_coalescing_factor = min(64, coalescing_factor) / sm_factor * split_factor;
				int log2_sm_coalescing_factor = log2(sm_coalescing_factor);
				IntPtr rg_start_index = (current_offset >> (3 + log2_sm_coalescing_factor)) & ((1 << (9 - log2_sm_coalescing_factor - 3)) -1);
				for (int index = 0; index < split_factor; index++) {
					IntPtr rg_index = rg_start_index * split_factor + index;
					if(!previous_frame->entries[previous_offset].is_pt_reordering[rg_index]) {
						stop_loop = true;
						break;
					}
				}
				if (stop_loop)
					break;
			       count = split_factor;	
			}
		}
#ifdef DEBUG
		log_file << "[RADIX] Check reordering bit (check_rb) : " << count << std::endl;
#endif
		return count;
	}

	// TODO[ABC_sm_rg] 
	/**
	 * @brief Only use for split
	 * 	  Return split factor for split reordering (the size of split coalescing factor)
	 *
	 * @param current_frame Page Table of pte
	 * @param offset Offset of pte
	 * @return Whether this pte can use reordering
	 */
	int PageTableRadix::check_rb_split(PTFrame *previous_frame, IntPtr previous_offset, IntPtr current_offset) {
		int count;
		int sm_coalescing_factor = min(64, coalescing_factor) / sm_factor;
		int log2_sm_coalescing_factor = log2(sm_coalescing_factor);

		IntPtr rg_index = (current_offset >> (3 + log2_sm_coalescing_factor)) & ((1 << (9 - log2_sm_coalescing_factor + 3)) -1);
		bool origin_ro_bit = previous_frame->entries[previous_offset].is_pt_reordering[rg_index];

		previous_frame->entries[previous_offset].is_pt_reordering[rg_index] = true;
		count = check_rb(previous_frame, previous_offset, current_offset);
		previous_frame->entries[previous_offset].is_pt_reordering[rg_index] = origin_ro_bit;
#ifdef DEBUG
		log_file << "[RADIX] Check reordering bit (check_rb_split) : " << count << std::endl;
#endif
		return count;
	}
	
	// TODO[ABC_reordering]
	/**
	 * @brief Do reordering pte in reordering group
	 *
	 * @param current_frame Page Table of pte
	 * @param previous_frame Previous page dictionary of pte
	 * @param current_offset Offset of pte
	 * @param previous_offset Offset of page dictionary
	 * @param level Page Table level
	 * @param split_factor split factor for split reordering group
	 * @param is_undo reordering or reset reordering
	 */
	void PageTableRadix::do_reordering(PTFrame *current_frame, PTFrame *previous_frame, IntPtr current_offset, IntPtr previous_offset, int level, int split_factor, bool is_undo)
	{
#ifdef DEBUG
		log_file << "[RADIX] Let's update the pte (do_reordering) with offset: " << current_offset << " is undo : " << is_undo << std::endl;
#endif
		int sm_coalescing_factor = is_merge ? coalescing_factor : min(64, coalescing_factor) / sm_factor * split_factor;
		int log2_sm_coalescing_factor = log2(sm_coalescing_factor);

		int rg_size = sm_coalescing_factor * 8;
		IntPtr start_offset = (current_offset / rg_size) * rg_size;
		PTE tmp_pte[512];

		for(int index = 0; index < rg_size; index++) {
			IntPtr now_offset = start_offset + index;
			tmp_pte[now_offset] = current_frame->entries[now_offset].data.translation;
		}

		IntPtr rg_index = (current_offset >> (3 + log2_sm_coalescing_factor)) & ((1 << (9 - log2_sm_coalescing_factor + 3)) -1);
		for(int index = 0; index < rg_size; index++) {
			if (is_undo)
				stats.num_reordering_page_size[level - 1]--;
			else
				stats.num_reordering_page_size[level - 1]++;
			
			IntPtr now_offset = start_offset + index;
			
			// Calculate New Offset for DO REORDERING
			// 		9 - 3 - log2_coalescing_factor | 3bit | log2_coalescing_factor
			// now_offet = rg_index | cg_index | cg_offset
			// 		9 - 3 - log2_coalescing_factor | log2_coalescing_factor | 3bit
			// new_offset = rg_index | cg_offset | cg_index
			IntPtr new_cg_index = is_undo ? 
				now_offset & 0x7 :
				(now_offset >> (log2_sm_coalescing_factor)) & 0x7;
			IntPtr new_cg_offset = is_undo ?
				(now_offset >> 3) & ((1 << log2_sm_coalescing_factor) -1) :
				now_offset & ((1 << log2_sm_coalescing_factor) -1);
			IntPtr new_offset = is_undo ?
				 (rg_index << (3 + log2_sm_coalescing_factor)) | (new_cg_index << log2_sm_coalescing_factor) | (new_cg_offset) :
				 (rg_index << (3 + log2_sm_coalescing_factor)) | (new_cg_offset << (3)) | (new_cg_index);
		
			current_frame->entries[new_offset].data.translation = tmp_pte[now_offset];
			current_frame->entries[new_offset].data.translation.is_pt_reordering = is_undo ? false : true;
		}

		if (is_merge) {
			rg_index = rg_index / sm_factor;
			previous_frame->entries[previous_offset].is_pt_reordering[rg_index] = is_undo ? false : true;
		}
		else {
			rg_index = rg_index * split_factor;
			for ( int split_index = 0 ; split_index < split_factor; split_index++) {
				int now_rg_index = rg_index + split_index;
				previous_frame->entries[previous_offset].is_pt_reordering[now_rg_index] = is_undo ? false : true;
			}
		}
#ifdef DEBUG
		log_file << "[RADIX] Let's update the PTE (do_reordering) with offset: " << current_offset << " with split factor : " << split_factor << " with is_undo : " << is_undo << std::endl;
#endif
	}
	
	// TODO[ABC_sm_rg] : reset reordering 
	/**
	 * @brief undo reordering in merge rg
	 * 	  undo reordering in split rg * split factor
	 *
	 * @param current_frame Page Table of pte
	 * @param previous_frame Previous page dictionary of pte
	 * @param current_offset Offset of pte
	 * @param previous_offset Offset of page dictionary
	 * @param level Page Table level
	 */
	void PageTableRadix::undo_reordering(PTFrame *current_frame, PTFrame *previous_frame, IntPtr current_offset, IntPtr previous_offset, int level) {
#ifdef DEBUG
		log_file << "[RADIX] Let's update the pte (undo_reordering) with offset: " << current_offset << std::endl;
#endif
		// TODO[ABC_sm_rg] : get split factor for split
		int undo_split_factor = check_rb(previous_frame, previous_offset, current_offset); 
		if (undo_split_factor != 0) {
			if (is_merge) {
				int merge_rg_size = 8 * (coalescing_factor * sm_factor);
				IntPtr merge_start_offset = (current_offset / merge_rg_size) * merge_rg_size;
				for(int merge_index = 0; merge_index < sm_factor; merge_index++) {
					IntPtr merge_offset = merge_start_offset + merge_index * coalescing_factor * 8;
					do_reordering(current_frame, previous_frame, merge_offset, previous_offset, level, undo_split_factor, true);
				}
			}
			else {
				do_reordering(current_frame, previous_frame, current_offset, previous_offset, level, undo_split_factor, true);
			}
		}
	}
	
	// TODO[ABC_sm_rg] : reordering 
	/**
	 * @brief Do reordering pte in reordering group
	 * 	  reordering for merge rg or split rg
	 *
	 * @param current_frame Page Table of pte
	 * @param previous_frame Previous page dictionary of pte
	 * @param current_offset Offset of pte
	 * @param previous_offset Offset of page dictionary
	 * @param level Page Table level
	 */
	void PageTableRadix::sm_do_reordering(PTFrame *current_frame, PTFrame *previous_frame, IntPtr current_offset, IntPtr previous_offset, int level) {
#ifdef DEBUG
		log_file << "[RADIX] Let's update the pte (sm_do_reordering) with offset: " << current_offset << std::endl;
#endif
		// TODO[ABC_coalescing_access]
		if(use_packing_access) {
			// TODO[ABC_sm_rg] : reordering merge rg
			// reordering all rg in merge rg
			if (is_merge) {
				int merge_rg_size = 8 * (coalescing_factor * sm_factor);
				IntPtr merge_start_offset = (current_offset / merge_rg_size) * merge_rg_size;
				for(int merge_index = 0; merge_index < sm_factor; merge_index++) {
					IntPtr merge_offset = merge_start_offset + merge_index * coalescing_factor * 8;
					do_reordering(current_frame, previous_frame, merge_offset, previous_offset, level, 1, false);
				}
			}
			// TODO[ABC_sm_rg] : reordering split rg
			// get split factor for reordering
			// undo reordering in split rg * split factor
			// do reordering in split rg * split factor
			else {
				int do_split_factor = check_rb_split(previous_frame, previous_offset, current_offset); 
				int split_rg_size = 8 * (min(64, coalescing_factor) / sm_factor) * do_split_factor;
				IntPtr split_start_offset = (current_offset / split_rg_size) * split_rg_size;
				for(int split_index = 0; split_index < split_rg_size; split_index++) {
					IntPtr split_offset = split_start_offset + split_index;
					undo_reordering(current_frame, previous_frame, split_offset, previous_offset, level);
				}
				do_reordering(current_frame, previous_frame, current_offset, previous_offset, level, do_split_factor, false);
			}
		}
	}
}

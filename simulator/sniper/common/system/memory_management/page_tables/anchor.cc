#include "anchor.h"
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

#define DEBUG_1 (1)

namespace ParametricDramDirectoryMSI
{

	/**
	 * @brief Constructor for the PageTableAnchor class.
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

	PageTableAnchor::PageTableAnchor(int core_id, String name, String type, int page_sizes, int *page_size_list, int levels, int frame_size, bool is_guest, int default_aps, bool selection_aps)
		: PageTable(core_id, name, type, page_sizes, page_size_list, is_guest),
		  m_frame_size(frame_size),
		  levels(levels),
		  default_aps(default_aps),
		  selection_aps(selection_aps)
	{
		log_file = std::ofstream();
		log_file_name = std::string(name.c_str()) + ".pagetable.log." + std::to_string(core_id);
		log_file_name = std::string(Sim()->getConfig()->getOutputDirectory().c_str()) + "/" + log_file_name;
		log_file.open(log_file_name.c_str());

		log_file << "[Page Table] Creating Radix-based Bifrost page table" << std::endl;

		bzero(&stats, sizeof(stats));

		registerStatsMetric(name, core_id, "page_faults", &stats.page_faults);
		registerStatsMetric(name, core_id, "page_table_walks", &stats.page_table_walks);
		registerStatsMetric(name, core_id, "ptw_num_cache_accesses", &stats.ptw_num_cache_accesses);
		registerStatsMetric(name, core_id, "pf_num_cache_accesses", &stats.pf_num_cache_accesses);
		registerStatsMetric(name, core_id, "allocated_frames", &stats.allocated_frames);

		stats.page_size_discovery = new UInt64[m_page_sizes];
		stats.page_size_discovery_coalescing = new UInt64[m_page_sizes];	//TODO[Bifrost]
		stats.page_size_discovery_packing = new UInt64[m_page_sizes];		//TODO[Bifrost] 

		stats.num_page_size = new UInt64[m_page_sizes];
		stats.num_page_size_coalescing = new UInt64[m_page_sizes];	// TODO[Bifrost]
		stats.num_page_size_packing = new UInt64[m_page_sizes];		// TODO[Bifrost]

		for (int i = 0; i < m_page_sizes; i++)
		{
			stats.page_size_discovery[i] = 0;
			stats.page_size_discovery_coalescing[i] = 0;	// TODO[Bifrost]
			stats.page_size_discovery_packing[i] = 0;	// TODO[Bifrost]

			registerStatsMetric(name, core_id, "page_size_discovery_" + itostr(i), &stats.page_size_discovery[i]);
			registerStatsMetric(name, core_id, "coalescing_page_size_discovery_" + itostr(i), &stats.page_size_discovery_coalescing[i]);	// TODO[Bifrost]
			registerStatsMetric(name, core_id, "reordering_page_size_discovery_" + itostr(i), &stats.page_size_discovery_packing[i]);	// TODO[Bifrost]
			
			stats.num_page_size[i] = 0;
			stats.num_page_size_coalescing[i] = 0;	// TODO[Bifrost]
			stats.num_page_size_packing[i] = 0;	// TODO[Bifrost]

			registerStatsMetric(name, core_id, "num_page_size_" + itostr(i), &stats.num_page_size[i]);
			registerStatsMetric(name, core_id, "num_coalescing_page_size_" + itostr(i), &stats.num_page_size_coalescing[i]);	// TODO[Bifrost]
			registerStatsMetric(name, core_id, "num_reordering_page_size_" + itostr(i), &stats.num_page_size_packing[i]);		// TODO[Bifrost]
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
			root->entries[i].data.directory.next_level = NULL;
			root->entries[i].data.directory.aps_bit = 0;			//TODO[Bifrost]
			for (int j = 0; j < 8; j++)
				root->entries[i].data.directory.pr_bit[j] = false;	//TODO[Biforst]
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

	PTWResult PageTableAnchor::initializeWalk(IntPtr address, bool count, bool is_prefetch, bool restart_walk_after_fault)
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
		IntPtr previous_offset = static_cast<IntPtr>(-1);	//TODO[Bifrost]

		// Start the walk from the root
		PTFrame *current_frame = root;
		PTFrame *previous_frame = NULL;				//TODO[Bifrost]

#ifdef DEBUG
		log_file << "[RADIX] Accessing PT address: " << address << " at level: " << levels << " with offset: " << offset << std::endl;
#endif

		IntPtr ppn_result;
		IntPtr page_size_result;

		int counter = 0;	// Stores the depth of the pointer-chasing
		int i = 0;		// Stores the page table id

		int level = levels;
		SubsecondTime pwc_latency = SubsecondTime::Zero();

		while (level > 0)
		{
			offset = (address >> (48 - 9 * (levels - level + 1))) & 0x1FF;

			if (current_frame->entries[offset].is_pte)
			{
				// TODO[Bifrost] : Offset Selection
				enum OffsetType {
				    ORIGINAL  = 0,
				    COALESCED = 1,
				    PACKED    = 2
				};
				
				OffsetType offset_type;
				int aps_value = previous_frame->entries[previous_offset].data.directory.aps_bit;		// TODO[Bifrost]
				bool pr_value;  
				if (aps_value < 3)
					pr_value = previous_frame->entries[previous_offset].data.directory.pr_bit[offset >> 6];			// TODO[Bifrost] : For Staus Sharing
				else
					pr_value = previous_frame->entries[previous_offset].data.directory.pr_bit[offset >> (aps_value + 3)];	// TODO[Bifrost] : For Default

				if (!aps_value)
					    offset_type = ORIGINAL;
				else if (!pr_value)
					    offset_type = COALESCED;
				else
					    offset_type = PACKED;
			
				// TODO[Bifrost] : Offset Calculation
				IntPtr coalesced_offset = get_coalesced_offset(offset, previous_offset, aps_value);
				IntPtr packed_offset = get_packed_offset(offset, previous_offset, aps_value);
				IntPtr cr_offset = offset & ((1 << aps_value) - 1);

				if (offset_type == ORIGINAL) {
#ifdef DEBUG
					log_file << "[RADIX] Access with ORIGINAL OFFSET : " << offset << std::endl;
#endif
					visited_pts.push_back(std::make_tuple(i, counter, (IntPtr)(current_frame->emulated_ppn * 4096 + offset * 8), current_frame->entries[offset].is_pte && current_frame->entries[offset].data.translation.valid));
				}
				else if (offset_type == COALESCED) {
#ifdef DEBUG
					log_file << "[RADIX] Access with ORIGINAL OFFSET : " << offset << " COALESCED OFFSET : " << coalesced_offset << std::endl;
#endif
					IntPtr fake_offset = coalesced_offset;
					if (current_frame->entries[coalesced_offset].data.translation.c_bit) {
						fake_offset = offset;
						offset = coalesced_offset;
					}
					visited_pts.push_back(std::make_tuple(i, counter, (IntPtr)(current_frame->emulated_ppn * 4096 + offset * 8), current_frame->entries[offset].is_pte && current_frame->entries[offset].data.translation.valid));

					// When aps < 4, coalesced entry and original l1_entry are in same cache block
					// So, not need to request fake offset
					if ((aps_value > 3) & (default_aps < 7))
						visited_pts.push_back(std::make_tuple(-1, counter, (IntPtr)(current_frame->emulated_ppn * 4096 + fake_offset * 8), current_frame->entries[fake_offset].is_pte && current_frame->entries[fake_offset].data.translation.valid));
				}
				else {
#ifdef DEBUG
					log_file << "[RADIX] Access with ORIGINAL OFFSET : " << offset << " PACKED OFFSET : " << packed_offset << std::endl;
#endif
					offset = packed_offset;
					visited_pts.push_back(std::make_tuple(i, counter, (IntPtr)(current_frame->emulated_ppn * 4096 + offset * 8), current_frame->entries[offset].is_pte && current_frame->entries[offset].data.translation.valid));
				}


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
					if ((offset_type == COALESCED) & current_frame->entries[offset].data.translation.c_bit)
						stats.page_size_discovery_coalescing[level - 1]++;	// TODO[Bifrost]
					if (offset_type == PACKED)
						stats.page_size_discovery_packing[level - 1]++;		// TODO[Bifrost]
				}

				// TODO[Bifrost] : Address Calculation
				page_size_result = m_page_size_list[level - 1]; // If we hit at level 1 (last one), we return the page_size[1-1] = page_size[0] = 4KB
				ppn_result = current_frame->entries[offset].data.translation.ppn;
				if (current_frame->entries[offset].data.translation.c_bit)
					ppn_result += cr_offset;

				// TODO[Anchor]
				if (current_frame->entries[offset].data.translation.contiguity) {
					page_size_result = m_page_size_list[level - 1] + current_frame->entries[offset].data.translation.contiguity; 
					ppn_result = (current_frame->entries[offset].data.translation.ppn >> current_frame->entries[offset].data.translation.contiguity) << current_frame->entries[offset].data.translation.contiguity;
				}

#ifdef DEBUG
				log_file << "[RADIX] Found translation for address: " << address << " with ppn: " << current_frame->entries[offset].data.translation.ppn << " at level: " << level << " with page size: " << page_size_result << std::endl;
#endif

				break;
			}
			else
			{
#ifdef DEBUG
				log_file << "[RADIX] Accessing PT address: " << current_frame << " at level: " << level << " with offset: " << offset << std::endl;
#endif
				visited_pts.push_back(std::make_tuple(i, counter, (IntPtr)(current_frame->emulated_ppn * 4096 + offset * 8), current_frame->entries[offset].is_pte && current_frame->entries[offset].data.translation.valid));
#ifdef DEBUG
				log_file << "[RADIX] Pushed in visited: " << i << " " << counter << " " << (IntPtr)(current_frame->emulated_ppn * 4096 + offset * 8) << " " << (current_frame->entries[offset].is_pte && current_frame->entries[offset].data.translation.valid) << std::endl;
#endif

#ifdef DEBUG
				log_file << "[RADIX] Moving to the next level" << std::endl;
#endif
				// The entry was a pointer to the next level of the page table
				// We need to chase the pointer -> if the next level is NULL, we need to handle a page fault
				if (current_frame->entries[offset].data.directory.next_level == NULL)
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
					previous_offset = offset; // TODO[Bifrost]
					previous_frame = current_frame; // TODO[Bifrost]
					current_frame = current_frame->entries[offset].data.directory.next_level;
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

	int PageTableAnchor::updatePageTableFrames(IntPtr address, IntPtr core_id, IntPtr ppn, int page_size, std::vector<UInt64> frames)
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
				previous_frame->entries[previous_offset].data.directory.next_level = current_frame;

				bool is_pte = level == 1 ? true : false;
				for (int i = 0; i < m_frame_size; i++)
				{
					new_pt_frame->entries[i].is_pte = is_pte;
					
					if (is_pte) {
						new_pt_frame->entries[i].data.translation.valid = false;
						new_pt_frame->entries[i].data.translation.ppn = -1;
						new_pt_frame->entries[i].data.translation.c_bit = false;
						new_pt_frame->entries[i].data.translation.contiguity = 0; // TODO[Anchor]
					}
					else {
						new_pt_frame->entries[i].data.directory.next_level = NULL;

						if (level == 2) 
							new_pt_frame->entries[i].data.directory.aps_bit = default_aps > 6 ? 6 : default_aps;
							// new_pt_frame->entries[i].data.directory.aps_bit = (page_size - 12) > 6 ? 6 : page_size - 12;
						else
							new_pt_frame->entries[i].data.directory.aps_bit = 0;	

						for (int j = 0; j < 8; j++)
							new_pt_frame->entries[i].data.directory.pr_bit[j] = false;		
					}	
				}
			}
			else
			{

				// Allocate a new page table
				if (page_size == 21 && level == 2)
				{
#ifdef DEBUG
					log_file << "[RADIX] Let's update the PTE: " << current_frame << " with ppn: " << ppn << " at level: " << level << " with page size: " << page_size << std::endl;
#endif
					stats.num_page_size[level - 1]++;

					current_frame->entries[offset].data.translation.valid = true;
					current_frame->entries[offset].data.translation.ppn = ppn;
					current_frame->entries[offset].data.translation.c_bit = false; 	//TODO[Bifrost]
					current_frame->entries[offset].data.translation.contiguity = 0; //TODO[Anchor]
					current_frame->entries[offset].is_pte = true;

					break;
				}
				else if (page_size > 12 && level == 1)	// TODO[Biforst]
				{

#ifdef DEBUG
					log_file << "[RADIX] Let's update the PTE (mTHP): " << current_frame << " with ppn: " << ppn << " at level: " << level << " with page size: " << page_size << std::endl;
#endif
					int mthp_size = page_size - 12;
					int num_page = pow(2, mthp_size);
					IntPtr start_offset = (offset / num_page) * num_page;

					for(int index = 0; index < num_page; index++) {
						IntPtr now_offset = start_offset + index;
						IntPtr now_ppn = ppn + index;
						
						stats.num_page_size[level - 1]++;

						current_frame->entries[now_offset].data.translation.valid = true;
						current_frame->entries[now_offset].data.translation.ppn = now_ppn;
						current_frame->entries[now_offset].data.translation.c_bit = false; 	//TODO[Bifrost]
						current_frame->entries[now_offset].data.translation.contiguity = 0; 	//TODO[Bifrost]
#ifdef DEBUG
						log_file << "[RADIX] Let's update the PTE (mTHP): " << current_frame << " with ppn: " << now_ppn << " with offset: " << now_offset << std::endl;
#endif
					}
#ifdef DEBUG
					log_file << "[RADIX] Let's update the PTE (mTHP): " << current_frame << " with ppn: " << ppn << " at level: " << level << " with page size: " << page_size << std::endl;
#endif
					break;
				}
				else if (page_size == 12 && level == 1)
				{

#ifdef DEBUG
					log_file << "[RADIX] Let's update the PTE: " << current_frame << " with ppn: " << ppn << " at level: " << level << " with page size: " << page_size << std::endl;
#endif
					stats.num_page_size[level - 1]++;

					current_frame->entries[offset].data.translation.valid = true;
					current_frame->entries[offset].data.translation.ppn = ppn;
					current_frame->entries[offset].data.translation.c_bit = false; 	//TODO[Bifrost]
					current_frame->entries[offset].data.translation.contiguity = 0;	//TODO[Bifrost]
					break;
				}

				previous_offset = offset; //TODO[Bfirost]
				previous_frame = current_frame;
				current_frame = current_frame->entries[offset].data.directory.next_level;
#ifdef DEBUG
				log_file << "[RADIX] Let's jump to the next level: " << current_frame << std::endl;
#endif
				level--;
				counter++;
			}
		}
		return frames_used;
	}

	void PageTableAnchor::deletePage(IntPtr address)
	{
#ifdef DEBUG
		log_file << "[RADIX] Deleting page that corresponds to address: " << address << std::endl;
#endif
		PTFrame *current_frame = root;
		PTFrame *previous_frame = NULL;	//TODO[Bifrost]

		IntPtr offset = (address >> 39) & 0x1FF;
		IntPtr previous_offset = static_cast<IntPtr>(-1);	//TODO[Bifrost]
		
		int level = levels;
		int counter = 0;
		
		while (level > 0)
		{
			offset = (address >> (48 - 9 * (levels - level + 1))) & 0x1FF;


			if (current_frame->entries[offset].is_pte)
			{
#ifdef DEBUG
				log_file << "[RADIX] Found the PTE for address: " << address << " at level: " << level << " with offset: " << offset << std::endl;
#endif
				// TODO[Bifrost] : Undo coalescing and packing
				int aps_value = previous_frame->entries[previous_offset].data.directory.aps_bit;		// TODO[Bifrost]
				bool pr_value;  
				if (aps_value < 3)
					pr_value = previous_frame->entries[previous_offset].data.directory.pr_bit[offset >> 6];			// TODO[Bifrost] : For Staus Sharing
				else
					pr_value = previous_frame->entries[previous_offset].data.directory.pr_bit[offset >> (aps_value + 3)];	// TODO[Bifrost] : For Default

				// TODO[Bifrost] : Packing
				if (pr_value)
					undo_packing(current_frame, offset, previous_frame, previous_offset, aps_value);

				// TODO[Bifrost] : Coalescing
				IntPtr coalesced_offset = get_coalesced_offset(offset, previous_offset, aps_value);
				if (current_frame->entries[coalesced_offset].data.translation.c_bit)
					undo_coalescing(current_frame, offset, previous_offset, aps_value);

				current_frame->entries[offset].data.translation.valid = false;
				current_frame->entries[offset].data.translation.ppn = -1;
				break;
			}
			else
			{
				// Move to the next level of the page table
				previous_offset = offset; // TODO[Bifrost]
				previous_frame = current_frame; // TODO[Bifrost]
				current_frame = current_frame->entries[offset].data.directory.next_level;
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
	IntPtr PageTableAnchor::getPhysicalSpace(int size)
	{
		// We directly ask it from the VirtuOS
		MimicOS* os;
		if (is_guest)
			os = Sim()->getMimicOS_VM();
		else
			os = Sim()->getMimicOS();
		
		return os->getMemoryAllocator()->handle_page_table_allocations(size);
	}
	
	/**
	 * @brief TODO[Biforst] Tranform from offset to coalesced_offset
	 *
	 * @param offset Offset of pte
	 * @param aps_value Aps value
	 * @return Coalesced Offset
	 */
	IntPtr PageTableAnchor::get_coalesced_offset(IntPtr offset, IntPtr previous_offset, int aps_value)
	{
		// 9 			= 9 - aps - 3	| 3		| aps                     
		// offset 		= pr_index	| cr_index 	| cr_offset
		// adv_value		= 0 or (cr_index + pr_index + previous_offset / aps + previous_offset % aps) % aps
		// coalesced_offset 	= pr_index	| cr_index	| 0
		// coalesced_offset 	= pr_index	| cr_index	| adv_value
		// 9 			= 9 - aps - 3	| aps		| 3                     
		// packed_offset 	= pr_index	| 0		| cr_index
		// packed_offset 	= pr_index	| adv_value	| cr_index
		IntPtr pr_index = offset >> (aps_value + 3);
		IntPtr cr_index = (offset >> aps_value) & ((1 << 3) - 1);
		// IntPtr cr_offset = offset & ((1 << aps_value) - 1);
		// To reduce cache conflict miss
		// IntPtr adv_value = 0;
		IntPtr adv_value = (cr_index + pr_index + (previous_offset & ((1 << aps_value) - 1)) + (previous_offset >> aps_value)) & ((1 << aps_value) - 1);

		IntPtr coalesced_offset = pr_index << (aps_value + 3) | cr_index << (aps_value) | adv_value;
		return coalesced_offset;
	}

	/**
	 * @brief TODO[Biforst] Tranform from offset to packed_offset
	 *
	 * @param offset Offset of pte
	 * @param aps_value Aps value
	 * @return Coalesced Offset
	 */
	IntPtr PageTableAnchor::get_packed_offset(IntPtr offset, IntPtr previous_offset, int aps_value)
	{
		// 9 			= 9 - aps - 3	| 3		| aps                     
		// offset 		= pr_index	| cr_index 	| cr_offset
		// adv_value		= 0 or (pr_index + previous_offset / aps + previous_offset % aps) % aps
		// coalesced_offset 	= pr_index	| cr_index	| adv_value
		// 9 			= 9 - aps - 3	| aps		| 3                     
		// packed_offset 	= pr_index	| adv_value	| cr_index
		IntPtr pr_index = offset >> (aps_value + 3);
		IntPtr cr_index = (offset >> aps_value) & ((1 << 3) - 1);
		// IntPtr cr_offset = offset & ((1 << aps_value) - 1);
		// To reduce cache conflict miss
		// IntPtr adv_value = 0;
		IntPtr adv_value = (pr_index + (previous_offset & ((1 << aps_value) - 1)) + (previous_offset >> aps_value)) & ((1 << aps_value) - 1);
		IntPtr packed_offset = pr_index << (aps_value + 3) | adv_value << (3) | cr_index;

		return packed_offset;
	}


	/**
	 * @brief TODO[Biforst] : Check whether this pte can use coalescing
	 *
	 * @param current_frame Page Table of pte
	 * @param offset Offset of pte
	 * @return Whether this pte can use coalescing
	 */
	bool PageTableAnchor::check_coalescing(PTFrame *current_frame, IntPtr offset, int aps_value)
	{
#ifdef DEBUG
		log_file << "[RADIX] Let's check coalescing (coalescing) with offset: " << offset << " with aps : " << aps_value << std::endl;
#endif
		int cr_size = pow(2, aps_value);
		IntPtr start_offset = (offset / cr_size) * cr_size;
		if (!current_frame->entries[start_offset].data.translation.valid)
			return false;
		IntPtr start_ppn = current_frame->entries[start_offset].data.translation.ppn;

		// Check PA aligned
		if ((start_ppn % cr_size) != 0)
			return false;

		// Check PA contiguous
		for(int index = 0; index < cr_size; index++) {
			IntPtr now_offset = start_offset + index;
			IntPtr now_ppn = start_ppn + index;
			if (!current_frame->entries[now_offset].data.translation.valid)
				return false;
			if (current_frame->entries[now_offset].data.translation.ppn != now_ppn)
				return false;
		}
		return true;
	}

	/**
	 * @brief TODO[Biforst] : Do coalescing (Form Original To Coalescing)
	 *
	 * @param current_frame Page Table of pte
	 * @param offset Offset of pte
	 * @param level Page Table level
	 */
	void PageTableAnchor::do_coalescing(PTFrame *current_frame, IntPtr offset, IntPtr previous_offset, int aps_value)
	{
		
		int cr_size = pow(2, aps_value);
		IntPtr start_offset = (offset / cr_size) * cr_size;
		for(int index = 0; index < cr_size; index++) {
			IntPtr now_offset = start_offset + index;
			IntPtr coalesced_offset = get_coalesced_offset(now_offset, previous_offset, aps_value);

			// Set Coalesced PTE
			if (now_offset == coalesced_offset) {
				current_frame->entries[now_offset].data.translation.valid = true;
				current_frame->entries[now_offset].data.translation.ppn = (current_frame->entries[now_offset].data.translation.ppn >> aps_value) << aps_value;
				current_frame->entries[now_offset].data.translation.c_bit = true;
			}
			// Reset Not Coalesced PTE
			else {	
				current_frame->entries[now_offset].data.translation.valid = false;
				current_frame->entries[now_offset].data.translation.ppn = -1;
				current_frame->entries[now_offset].data.translation.c_bit = false;
			}
			stats.num_page_size_coalescing[0]++;
		}
#ifdef DEBUG
		log_file << "[RADIX] Let's update the PTE (coalescing): " << current_frame << " with offset " << offset << std::endl;
#endif
	}
	
	/**
	 * @brief TODO[Biforst] : Undo coalescing (From Coalescing To Original)
	 *
	 * @param current_frame Page Table of pte
	 * @param offset Offset of pte
	 * @param level Page Table level
	 */
	void PageTableAnchor::undo_coalescing(PTFrame *current_frame, IntPtr offset, IntPtr previous_offset, int aps_value)
	{
		int cr_size = pow(2, aps_value);
		IntPtr start_offset = (offset / cr_size) * cr_size;
		for(int index = 0; index < cr_size; index++) {
			IntPtr now_offset = start_offset + index;
			IntPtr coalesced_offset = get_coalesced_offset(now_offset, previous_offset, aps_value);
			
			current_frame->entries[now_offset].data.translation.c_bit = false;
			current_frame->entries[now_offset].data.translation.valid = true;
			current_frame->entries[now_offset].data.translation.ppn = ((current_frame->entries[coalesced_offset].data.translation.ppn >> aps_value) << aps_value) + index;
			stats.num_page_size_coalescing[0]--;
		}
#ifdef DEBUG
		log_file << "[RADIX] Let's update the PTE (coalescing, undo): " << current_frame << " with offset " << offset << std::endl;
#endif
	}
	
	/**
	 * @brief TODO[Biforst] Check whether this pte can use packing
	 *
	 * @param current_frame Page Table of pte
	 * @param offset Offset of pte
	 * @return Whether this pte can use packing
	 */
	bool PageTableAnchor::check_packing(PTFrame *current_frame, IntPtr offset, IntPtr previous_offset, int aps_value)
	{
#ifdef DEBUG
		log_file << "[RADIX] Let's check packing with offset: " << offset << " with aps: " << aps_value << std::endl;
#endif
		int cr_size = pow(2, aps_value);
		int pr_size = (aps_value < 3) ? 64 : cr_size * 8;	// TODO[Bifrost] : Status Sharing

		IntPtr start_offset = (offset / pr_size) * pr_size;
		for(int index = 0; index < pr_size; index += cr_size) {
			IntPtr now_offset = start_offset + index;
			IntPtr coalesced_offset = get_coalesced_offset(now_offset, previous_offset, aps_value);

			if (!current_frame->entries[coalesced_offset].data.translation.valid)
				return false;
			if (!current_frame->entries[coalesced_offset].data.translation.c_bit)
				return false;
		}
		return true;
	}
	
	/**
	 * @brief TODO[Biforst] : Do packing (From Coalescing to Packing)
	 *
	 * @param current_frame Page Table of pte
	 * @param offset Offset of pte
	 * @return Whether this pte can use packing
	 */
	void PageTableAnchor::do_packing(PTFrame *current_frame, IntPtr offset, PTFrame *previous_frame, IntPtr previous_offset, int aps_value) 
	{
		int cr_size = pow(2, aps_value);
		int pr_size = (aps_value < 3) ? 64 : cr_size * 8;	// TODO[Bifrost] : Status Sharing

		// Store PTE
		PTE tmp_pte[m_frame_size];
		IntPtr start_offset = (offset / pr_size) * pr_size;
		for(int index = 0; index < pr_size; index += cr_size) {
			IntPtr now_offset = start_offset + index;
			IntPtr coalesced_offset = get_coalesced_offset(now_offset, previous_offset, aps_value);

			tmp_pte[coalesced_offset] = current_frame->entries[coalesced_offset].data.translation;
		}
				
		// Reset Packed PTE
		for(int index = 0; index < pr_size; index += cr_size) {
			IntPtr now_offset = start_offset + index;
			IntPtr coalesced_offset = get_coalesced_offset(now_offset, previous_offset, aps_value);

			current_frame->entries[coalesced_offset].data.translation.valid = false;
			current_frame->entries[coalesced_offset].data.translation.ppn = -1;
			current_frame->entries[coalesced_offset].data.translation.c_bit = false;
		}
		
		// Set Coalesced PTE
		for(int index = 0; index < pr_size; index += cr_size) {
			IntPtr now_offset = start_offset + index;
			IntPtr coalesced_offset = get_coalesced_offset(now_offset, previous_offset, aps_value);
			IntPtr packed_offset = get_packed_offset(now_offset, previous_offset, aps_value);

			current_frame->entries[packed_offset].data.translation = tmp_pte[coalesced_offset];
			stats.num_page_size_packing[0]++;
		}
					
		// Set Packing Region Bit
		if (aps_value < 3)
			previous_frame->entries[previous_offset].data.directory.pr_bit[offset >> 6] = true;			// TODO[Bifrost] : For Staus Sharing
		else
			previous_frame->entries[previous_offset].data.directory.pr_bit[offset >> (aps_value + 3)] = true;	// TODO[Bifrost] : For Default

#ifdef DEBUG
		log_file << "[RADIX] Let's update the PTE (packing): " << current_frame << " with offset " << offset << std::endl;
#endif
	}
	
	/**
	 * @brief TODO[Biforst] : Undo packing (Form Packing To Coalescing)
	 *
	 * @param current_frame Page Table of pte
	 * @param offset Offset of pte
	 * @return Whether this pte can use coalescing
	 */
	void PageTableAnchor::undo_packing(PTFrame *current_frame, IntPtr offset, PTFrame *previous_frame, IntPtr previous_offset, int aps_value) 
	{
		int cr_size = pow(2, aps_value);
		int pr_size = (aps_value < 3) ? 64 : cr_size * 8;	// TODO[Bifrost] : Status Sharing

		// Store PTE
		PTE tmp_pte[m_frame_size];
		IntPtr start_offset = (offset / pr_size) * pr_size;
		for(int index = 0; index < pr_size; index += cr_size) {
			IntPtr now_offset = start_offset + index;
			IntPtr packed_offset = get_packed_offset(now_offset, previous_offset, aps_value);
			tmp_pte[packed_offset] = current_frame->entries[packed_offset].data.translation;
		}
		
		// Reset Packed PTE
		for(int index = 0; index < pr_size; index += cr_size) {
			IntPtr now_offset = start_offset + index;
			IntPtr packed_offset = get_packed_offset(now_offset, previous_offset, aps_value);

			current_frame->entries[packed_offset].data.translation.valid = false;
			current_frame->entries[packed_offset].data.translation.ppn = -1;
			current_frame->entries[packed_offset].data.translation.c_bit = false;
			stats.num_page_size_packing[0]--;
		}
		
		// Set Coalesced PTE
		for(int index = 0; index < pr_size; index += cr_size) {
			IntPtr now_offset = start_offset + index;
			IntPtr coalesced_offset = get_coalesced_offset(now_offset, previous_offset, aps_value);
			IntPtr packed_offset = get_packed_offset(now_offset, previous_offset, aps_value);
			
			current_frame->entries[coalesced_offset].data.translation = tmp_pte[packed_offset];
		}

		// Set Packing Region Bit
		if (aps_value < 3)
			previous_frame->entries[previous_offset].data.directory.pr_bit[offset >> 6] = false;			// TODO[Bifrost] : For Staus Sharing
		else
			previous_frame->entries[previous_offset].data.directory.pr_bit[offset >> (aps_value + 3)] = false;	// TODO[Bifrost] : For Default
#ifdef DEBUG
		log_file << "[RADIX] Let's update the PTE (packing, undo): " << current_frame << " with offset " << offset << std::endl;
#endif
	}
	
	int PageTableAnchor::count_cache_block_for_bifrost(PTFrame *current_frame, int aps_value)
	{
		int cr_size = pow(2, aps_value);
		int pr_size = (aps_value < 3) ? 64 : cr_size * 8;	
		int cache_block_in_pt = 0;
		for(IntPtr packing_offset = 0; packing_offset < m_frame_size; packing_offset += pr_size) {
			// Counut # of cache block in pr
			int cache_block_in_pr = 0;
			for(IntPtr cb_offset = packing_offset; cb_offset < packing_offset + pr_size; cb_offset += 8) {
				for(IntPtr now_offset = cb_offset; now_offset < cb_offset + 8; now_offset ++) {
					if (current_frame->entries[now_offset].data.translation.valid) {
						cache_block_in_pr++;
						break;
					}
				}
			}

			if (aps_value == 0) {
				cache_block_in_pt += cache_block_in_pr;
			}
			else {
				// Counut # of coalesced_entry in packing region
				int num_coalesced_entry = 0;
				for(IntPtr coalescing_offset = packing_offset; coalescing_offset < packing_offset + pr_size; coalescing_offset += cr_size) {
					if(check_coalescing(current_frame, coalescing_offset, aps_value))  
						num_coalesced_entry++;
				}

				// Counut # of cache block with coalescing/packing
				if (aps_value < 3) {
					if(aps_value * num_coalesced_entry == 32)	// Packing
						cache_block_in_pt += 4 / aps_value;
					else						// Coalescing
						cache_block_in_pt += cache_block_in_pr;
				}
				else {
					if (num_coalesced_entry == 8)			// Packing
						cache_block_in_pt++;
					else						// Coalescing
						cache_block_in_pt += cache_block_in_pr - (pow(2,aps_value-3) - 1) * num_coalesced_entry;
				}
			}
		}
		return cache_block_in_pt;
	}

	void PageTableAnchor::select_pt_aps(PTFrame *current_frame, PTFrame *previous_frame, IntPtr previous_offset) 
	{
		int aps_value = previous_frame->entries[previous_offset].data.directory.aps_bit;
		int cr_size = pow(2, aps_value);
		int pr_size = (aps_value < 3) ? 64 : cr_size * 8;	// TODO[Bifrost] : Status Sharing

		if (aps_value != 0) {
			// Undo Packing
			for(IntPtr offset = 0; offset < m_frame_size; offset += pr_size) {
				bool pr_value;  
				if (aps_value < 3)
					pr_value = previous_frame->entries[previous_offset].data.directory.pr_bit[offset >> 6];			// TODO[Bifrost] : For Staus Sharing
				else
					pr_value = previous_frame->entries[previous_offset].data.directory.pr_bit[offset >> (aps_value + 3)];	// TODO[Bifrost] : For Default

				if (pr_value)
					undo_packing(current_frame, offset, previous_frame, previous_offset, aps_value);
			}
			
			// Undo Coalescing
			for(IntPtr offset = 0; offset < m_frame_size; offset += cr_size) {
				IntPtr coalesced_offset = get_coalesced_offset(offset, previous_offset, aps_value);
				if (current_frame->entries[coalesced_offset].data.translation.c_bit)
					undo_coalescing(current_frame, offset, previous_offset, aps_value);
			}
		}

		// Find Optimal APS And Update APS
		int opt_aps_value = 0;
		int min_cache_block = 64;
		for(int tmp_aps_value = 0; tmp_aps_value < 7; tmp_aps_value++) {
			int num_cache_block = count_cache_block_for_bifrost(current_frame, tmp_aps_value);
			if (num_cache_block < min_cache_block) {
				opt_aps_value = tmp_aps_value;
				min_cache_block = num_cache_block;
			}
		}
		previous_frame->entries[previous_offset].data.directory.aps_bit = opt_aps_value;
		cr_size = pow(2, opt_aps_value);
		pr_size = (opt_aps_value < 3) ? 64 : cr_size * 8;	// TODO[Bifrost] : Status Sharing
		
		// Do Coalescing With Optimal APS
		for(IntPtr offset = 0; offset < m_frame_size; offset += cr_size) {
			bool can_coalescing = check_coalescing(current_frame, offset, opt_aps_value);    
			if (can_coalescing)
				do_coalescing(current_frame, offset, previous_offset, opt_aps_value);
		}
		
		// Do Packing With Optimal APS
		for(IntPtr offset = 0; offset < m_frame_size; offset += pr_size) {
			bool can_packing = check_packing(current_frame, offset, previous_offset, opt_aps_value);    
			if (can_packing)
				do_packing(current_frame, offset, previous_frame, previous_offset, opt_aps_value);
		}
#ifdef DEBUG
		log_file << "[RADIX] Change APS value from " << aps_value << " to " << opt_aps_value << std::endl;
#endif
	}
	
	// TODO[Anchor]
	void PageTableAnchor::scan_pt_for_aps(PTFrame *current_frame, int level) 
	{
		for (IntPtr offset = 0; offset < m_frame_size; offset++) 
		{
			// Huge page : Pass
			if (current_frame->entries[offset].is_pte)
				continue;

			PTFrame *next_frame = current_frame->entries[offset].data.directory.next_level;
			if (next_frame) {
				// Page Table : Select APS
				if (level == 2)
					select_pt_aps(next_frame, current_frame, offset);
				// Page Directory : Page table scan
				else
					scan_pt_for_aps(next_frame, level - 1);
			}
		}
	}
	
	// TODO[Anchor]
	uint64_t PageTableAnchor::count_tlb_entry_for_anchor(PTFrame *current_frame, int anchor_distance)
	{
		int anchor_size = pow(2, anchor_distance);
		uint64_t tlb_entry_in_pt = 0;
		for(IntPtr anchor_offset = 0; anchor_offset < m_frame_size; anchor_offset += anchor_size) {
			int contiguity = 0;
			bool can_coalesce = true;

			// check valid
			if (!current_frame->entries[anchor_offset].data.translation.valid) 
				can_coalesce = false;
			else
				contiguity++;

			// check align
			IntPtr start_ppn = current_frame->entries[anchor_offset].data.translation.ppn;
			if ((start_ppn % anchor_size) != 0)
				can_coalesce = false;

			// count anchor value
			if (can_coalesce) {
				for(int index = 0; index < anchor_size; index++) {
					IntPtr now_offset = anchor_offset + index;
					IntPtr now_ppn = start_ppn + index;
					if (!current_frame->entries[now_offset].data.translation.valid)
						break;
					if (current_frame->entries[now_offset].data.translation.ppn != now_ppn)
						break;
					contiguity++;
				}
			}

			contiguity = log2(contiguity);
			contiguity = pow(2, contiguity);
			if (contiguity)
				tlb_entry_in_pt++;

			for(int index = contiguity; index < anchor_size; index++) {
				IntPtr now_offset = anchor_offset + index;
				if (current_frame->entries[now_offset].data.translation.valid)
					tlb_entry_in_pt++;
			}
		}
		return tlb_entry_in_pt;
	}

	// TODO[Anchor]
	void PageTableAnchor::set_anchor(PTFrame *current_frame, int anchor_distance)
	{
		int anchor_size = pow(2, anchor_distance);
		uint64_t tlb_entry_in_pt = 0;
		for(IntPtr anchor_offset = 0; anchor_offset < m_frame_size; anchor_offset += anchor_size) {
			int contiguity = 0;
			bool can_coalesce = true;

			// check valid
			if (!current_frame->entries[anchor_offset].data.translation.valid) 
				can_coalesce = false;
			else
				contiguity++;

			// check align
			IntPtr start_ppn = current_frame->entries[anchor_offset].data.translation.ppn;
			if ((start_ppn % anchor_size) != 0)
				can_coalesce = false;

			// count anchor value
			if (can_coalesce) {
				for(int index = 0; index < anchor_size; index++) {
					IntPtr now_offset = anchor_offset + index;
					IntPtr now_ppn = start_ppn + index;
					if (!current_frame->entries[now_offset].data.translation.valid)
						break;
					if (current_frame->entries[now_offset].data.translation.ppn != now_ppn)
						break;
					contiguity++;
				}
			}
			
			contiguity = log2(contiguity);
			for(int index = 0; index < pow(2, contiguity); index++) {
				IntPtr now_offset = anchor_offset + index;
				current_frame->entries[now_offset].data.translation.contiguity = contiguity;
			}
		}
	}
	
	// TODO[Anchor]
	std::array<uint64_t, 9> PageTableAnchor::scan_pt_for_anchor(PTFrame *current_frame, int level) 
	{
		std::array<uint64_t, 9> anchor_histogram{};
		for (IntPtr offset = 0; offset < m_frame_size; offset++) 
		{
			if (current_frame->entries[offset].is_pte)
				continue;

			PTFrame *next_frame = current_frame->entries[offset].data.directory.next_level;
			if (next_frame) {
				if (level == 2) {
					for (int anchor_distance = 0; anchor_distance < 9; anchor_distance++)
						anchor_histogram[anchor_distance] += count_tlb_entry_for_anchor(next_frame, anchor_distance);
				}
				else {
					std::array<uint64_t, 9> child_histogram = scan_pt_for_anchor(next_frame, level - 1);
					for (int anchor_distance = 0; anchor_distance < 9; anchor_distance++)
						anchor_histogram[anchor_distance] += child_histogram[anchor_distance];
				}
			}
		}
		return anchor_histogram;
	}
	
	// TODO[Anchor]
	void PageTableAnchor::scan_pt_for_anchor_set(PTFrame *current_frame, int level, int anchor_distance) 
	{
		for (IntPtr offset = 0; offset < m_frame_size; offset++) 
		{
			if (current_frame->entries[offset].is_pte)
				continue;

			PTFrame *next_frame = current_frame->entries[offset].data.directory.next_level;
			if (next_frame) {
				if (level == 2)
					set_anchor(next_frame, anchor_distance);
				else
					scan_pt_for_anchor_set(next_frame, level - 1, anchor_distance);
			}
		}
	}

	// TODO[Anchor]
	void PageTableAnchor::scan_pt()
	{
		int min_bin = 0;
		if ((0 < default_aps) & (default_aps < 9)) 
		{
			min_bin = default_aps;
		}
		else
		{
			// 1. Count # TLB entry
			std::array<uint64_t, 9> anchor_histogram = scan_pt_for_anchor(root, levels);

			// 2. Select Contiguity
			uint64_t min_value = anchor_histogram[0];
			for (int i = 1; i < 9; i++) {
				if (anchor_histogram[i] < anchor_histogram[min_bin]) {
					min_bin = i;
					min_value = anchor_histogram[i];
				}
			}
		}

#ifdef DEBUG_1
		log_file << "[RADIX] --------------------------------------------" << std::endl;
		log_file << "[RADIX] Select contiguity as : " << min_bin << std::endl;
		log_file << "[RADIX] --------------------------------------------" << std::endl;
#endif

		// 3. Set Contiguity
		scan_pt_for_anchor_set(root, levels, min_bin);
	}	
}

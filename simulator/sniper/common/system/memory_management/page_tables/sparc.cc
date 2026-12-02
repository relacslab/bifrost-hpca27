#include "sparc.h"
#include "pagetable.h"
#include "simulator.h"
#include "physical_memory_allocator.h"
#include "mimicos.h"

// #define DEBUG (1)
namespace ParametricDramDirectoryMSI
{

	/**
	 * @brief Constructor for the PageTableSPARC class.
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

	PageTableSPARC::PageTableSPARC(int core_id, String name, String type, int page_sizes, int *page_size_list, int frame_size, bool is_guest)
		: PageTable(core_id, name, type, page_sizes, page_size_list, is_guest),
		  m_frame_size(frame_size)
	{
		log_file = std::ofstream();
		log_file_name = std::string(name.c_str()) + ".pagetable.log." + std::to_string(core_id);
		log_file_name = std::string(Sim()->getConfig()->getOutputDirectory().c_str()) + "/" + log_file_name;
		log_file.open(log_file_name.c_str());

		log_file << "[Page Table] Creating ARM 16KB  page table" << std::endl;
		bzero(&stats, sizeof(stats));

		registerStatsMetric(name, core_id, "page_faults", &stats.page_faults);
		registerStatsMetric(name, core_id, "page_table_walks", &stats.page_table_walks);
		registerStatsMetric(name, core_id, "ptw_num_cache_accesses", &stats.ptw_num_cache_accesses);
		registerStatsMetric(name, core_id, "pf_num_cache_accesses", &stats.pf_num_cache_accesses);
		registerStatsMetric(name, core_id, "allocated_frames", &stats.allocated_frames);

		stats.page_size_discovery = new UInt64[m_page_sizes];
		stats.num_page_size = new UInt64[m_page_sizes];

		for (int i = 0; i < m_page_sizes; i++)
		{
			stats.page_size_discovery[i] = 0;
			registerStatsMetric(name, core_id, "page_size_discovery_" + itostr(i), &stats.page_size_discovery[i]);
			stats.num_page_size[i] = 0;
			registerStatsMetric(name, core_id, "num_page_size_" + itostr(i), &stats.num_page_size[i]);
		}

		// @hsongara: Get the OS object
		MimicOS* os;
		if (is_guest)
			os = Sim()->getMimicOS_VM();
		else
			os = Sim()->getMimicOS();

		root = (HPTFrame *)malloc(sizeof(HPTFrame));
		root->entries = (HPTEntry *)malloc(sizeof(HPTEntry) * m_frame_size);
		root->emulated_ppn = os->getMemoryAllocator()->handle_page_table_allocations(8 * m_frame_size);

#ifdef DEBUG
		log_file << "Root frame: " << root << std::endl;
#endif

		for (int i = 0; i < m_frame_size; i++)
			root->entries[i].next_level = NULL;
	}

	IntPtr PageTableSPARC::hashFunction(IntPtr address, int table_size)
	{
		IntPtr result = CityHash64((const char *)&address, 8) % table_size;
		return result;
	}

	/**
	 * @brief Initializes a page table walk for a given address.
	 *
	 * @param address The virtual address to walk.
	 * @param count Boolean indicating if the walk should be counted in the statistics.
	 * @param is_prefetch Boolean indicating if this is a prefetch operation.
	 * @return PTWResult The result of the page table walk.
	 */
	PTWResult PageTableSPARC::initializeWalk(IntPtr address, bool count, bool is_prefetch, bool restart_walk_after_fault)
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

		PTFrame *current_frame;
		IntPtr offset = hashFunction(address >> 16, m_frame_size);
		IntPtr current_tag;
		bool tag_match;

		IntPtr ppn_result;
		IntPtr page_size_result;

		int counter = 0; 	// Stores the depth of the pointer-chasing
		int i = 0;		// Stores the page table id
		SubsecondTime pwc_latency = SubsecondTime::Zero();

		/*
#ifdef DEBUG
		log_file << "[HT] Start address translation at address: " << address << std::endl;
#endif

		visited_pts.push_back(std::make_tuple(i, counter, (IntPtr)(root->emulated_ppn * 8192 + offset * 8), false));
		counter++;
#ifdef DEBUG
		log_file << "[HT] Access memory at address: " << (IntPtr)(current_frame->emulated_ppn * 8192 + offset * 8) << " to access root" << std::endl;
#endif
		*/
		
		if (root->entries[offset].next_level == NULL) {
			if (restart_walk_after_fault)
				os->handle_page_fault(address, core_id, 0);

			is_pagefault = true;

			stats.page_faults++;
#ifdef DEBUG
			log_file << "[PAGE FAULT RESOLVED] for address: " << (address >> 13) << std::endl;
			log_file << std::endl;
#endif
			if (restart_walk_after_fault)
				goto restart_walk;
			else
				return PTWResult(page_size_result, visited_pts, ppn_result, pwc_latency, is_pagefault);
		}
		else
			current_frame = root->entries[offset].next_level;

		while(true) {
			visited_pts.push_back(std::make_tuple(i, counter, (IntPtr)(current_frame->emulated_ppn * 8192),  false));
			counter++;
#ifdef DEBUG
			log_file << "[HT] Access memory at address: " << (IntPtr)(current_frame->emulated_ppn * 8192) << " for tag mathcing" << std::endl;
#endif

			current_tag = current_frame->page_size ? (address >> (16 + 3)) : (address >> (13 + 3));
			tag_match = (current_tag == current_frame->tag);
			offset = current_frame->page_size ? (address >> 16) & 0x7 : (address >> 13) & 0x7;

			if (tag_match) {
				// visited_pts.push_back(std::make_tuple(i, counter, (IntPtr)(current_frame->emulated_ppn * 8192 + 32 + offset * 8), current_frame->entries[offset].valid));
				counter++;
#ifdef DEBUG
				log_file << "[HT] Access memory at address: " << (IntPtr)(current_frame->emulated_ppn * 8192 + 32 + offset * 8) << " for check PTE: " << current_frame->entries[offset].valid << std::endl;
#endif

			       	if (current_frame->entries[offset].valid) {
					if (count) {
						stats.page_size_discovery[current_frame->page_size]++;
					}

					ppn_result = current_frame->entries[offset].ppn;
					page_size_result = m_page_size_list[current_frame->page_size]; // If we hit at level 1 (last one), we return the page_size[1-1] = page_size[0] = 4KB
					break;
				}
			}

			if (current_frame->next_level == NULL) {
				if (restart_walk_after_fault)
					os->handle_page_fault(address, core_id, 0);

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
			
			current_frame = current_frame->next_level;
		}

#ifdef DEBUG
		log_file << "[RADIX] Finished walk for address: " << address << std::endl;
		log_file << "[RADIX] Final physical page number: " << ppn_result << std::endl;
		log_file << "[RADIX] Final page size: " << page_size_result << std::endl;
		log_file << "[RADIX] --------------------------------------------" << std::endl;
#endif
		return PTWResult(page_size_result, visited_pts, ppn_result, pwc_latency, is_pagefault);
	}
	
	int PageTableSPARC::updatePageTableFrames(IntPtr address, IntPtr core_id, IntPtr ppn, int page_size, std::vector<UInt64> frames)
	{
#ifdef DEBUG
		log_file << std::endl;
		log_file << "[RADIX] Updating page table frames for address: " << address << " with ppn: " << ppn << " and page size: " << page_size << std::endl;
#endif

		PTFrame *current_frame = NULL;

		IntPtr offset = hashFunction(address >> 16, m_frame_size);
		IntPtr current_tag;
		bool tag_match;
		bool size_match;
		
#ifdef DEBUG
		log_file << "[HT] Accessing root" << std::endl;
#endif
		if (root->entries[offset].next_level == NULL) {
#ifdef DEBUG
			log_file << "[HT] Current frame is NULL, Allocate frame" << std::endl;
#endif
			stats.allocated_frames++;
			PTFrame *new_pt_frame = new PTFrame;

			new_pt_frame->emulated_ppn = Sim()->getMimicOS()->getMemoryAllocator()->handle_fine_grained_page_table_allocations(96);
			new_pt_frame->next_level = NULL;
			new_pt_frame->page_size = page_size == 13 ? 0 : 1;
			new_pt_frame->tag = new_pt_frame->page_size ? (address >> (16 + 3)) : (address >> (13 + 3));
			new_pt_frame->entries = new PTEntry[8];
			for (int i = 0; i < 8; i++) {
				new_pt_frame->entries[i].ppn = -1;
				new_pt_frame->entries[i].valid = false;
			}

			root->entries[offset].next_level = new_pt_frame;
		}
		current_frame = root->entries[offset].next_level;

		while(true) {
#ifdef DEBUG
			log_file << "[HT] Accessing frame: " << current_frame << std::endl;
#endif
			current_tag = current_frame->page_size ? (address >> (16 + 3)) : (address >> (13 + 3));
			tag_match = (current_tag == current_frame->tag);
			size_match= current_frame->page_size ? (page_size == 16) : (page_size == 13);
			offset = current_frame->page_size ? (address >> 16) & 0x7 : (address >> 13) & 0x7;

			if (tag_match & size_match) {
#ifdef DEBUG
				log_file << "[HT] Current PTE is NULL, Allocate PTE" << std::endl;
#endif
				stats.num_page_size[current_frame->page_size]++;

				current_frame->entries[offset].ppn = ppn;
				current_frame->entries[offset].valid = true;
				break;
			}

			if (current_frame->next_level == NULL) {
#ifdef DEBUG
				log_file << "[HT] Current frame is NULL, Allocate frame" << std::endl;
#endif
				stats.allocated_frames++;
				PTFrame *new_pt_frame = new PTFrame;

				new_pt_frame->emulated_ppn = Sim()->getMimicOS()->getMemoryAllocator()->handle_fine_grained_page_table_allocations(96);
				new_pt_frame->next_level = NULL;
				new_pt_frame->page_size = page_size == 13 ? 0 : 1;
				new_pt_frame->tag = new_pt_frame->page_size ? (address >> (16 + 3)) : (address >> (13 + 3));
				new_pt_frame->entries = new PTEntry[8];
				for (int i = 0; i < 8; i++) {
					new_pt_frame->entries[i].ppn = -1;
					new_pt_frame->entries[i].valid = false;
				}
				
				current_frame->next_level = new_pt_frame;
			}
			current_frame = current_frame->next_level;
		}
		return 0;
	}

	void PageTableSPARC::deletePage(IntPtr address)
	{
#ifdef DEBUG
		log_file << "[RADIX] Deleting page that corresponds to address: " << address << std::endl;
#endif
		PTFrame *current_frame;
		IntPtr offset = hashFunction(address >> 16, m_frame_size);
		IntPtr current_tag;
		bool tag_match;

		current_frame = root->entries[offset].next_level;
		while(true) {
			current_tag = current_frame->page_size ? (address >> (16 + 3)) : (address >> (13 + 3));
			tag_match = (current_tag == current_frame->tag);
			offset = current_frame->page_size ? (address >> 16) & 0x7 : (address >> 13) & 0x7;

			if (tag_match) {
			       	if (current_frame->entries[offset].valid) {
#ifdef DEBUG
					log_file << "[RADIX] Found the PTE for address: " << address << std::endl;
#endif
					current_frame->entries[offset].valid = false;
					current_frame->entries[offset].ppn = -1;
					break;
				}
			}
			current_frame = current_frame->next_level;
		}
	}

	/**
	 * @brief Allocates physical space for the page table.
	 *
	 * @param size The size of the physical space to allocate.
	 * @return IntPtr The physical address of the allocated space.
	 */
	IntPtr PageTableSPARC::getPhysicalSpace(int size)
	{
		// We directly ask it from the VirtuOS
		MimicOS* os;
		if (is_guest)
			os = Sim()->getMimicOS_VM();
		else
			os = Sim()->getMimicOS();
		
		return os->getMemoryAllocator()->handle_page_table_allocations(size);
	}
}

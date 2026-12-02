#include "lvm.h"
#include "pagetable.h"
#include "simulator.h"
#include "physical_memory_allocator.h"
#include "mimicos.h"

// #define DEBUG (1)
namespace ParametricDramDirectoryMSI
{

	PageTableLVM::PageTableLVM(int core_id, String name, String type, int page_sizes, int *page_size_list, int levels, int frame_size, bool is_guest)
		: PageTable(core_id, name, type, page_sizes, page_size_list, is_guest),
		  m_frame_size(frame_size),
		  levels(levels)
	{
		log_file = std::ofstream();
		log_file_name = std::string(name.c_str()) + ".pagetable.log." + std::to_string(core_id);
		log_file_name = std::string(Sim()->getConfig()->getOutputDirectory().c_str()) + "/" + log_file_name;
		log_file.open(log_file_name.c_str());

		log_file << "[Page Table] Creating LVM page table" << std::endl;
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

		root = (Model *)malloc(sizeof(Model));

		// Init root model
		root->entries = new ME[1];
		root->emulated_pa = os->getMemoryAllocator()->handle_fine_grained_page_table_allocations(16);

		// Init root model entry
		root->entries[0].valid = false;
		root->entries[0].is_leaf = false;
		root->entries[0].slope = -1;
		root->entries[0].intercept = -1;
		root->entries[0].next_level.model = NULL;


#ifdef DEBUG
		log_file << "Root model entry: " << root << std::endl;
#endif
	}

	PTWResult PageTableLVM::initializeWalk(IntPtr address, bool count, bool is_prefetch, bool restart_walk_after_fault)
	{

#ifdef DEBUG
		log_file << std::endl;
		log_file << "[LVM] --------------------------------------------" << std::endl;
		log_file << "[LVM] LVM is coming.. with address " << address << std::endl;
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

		ME current_me = root->entries[0];
		PTE current_pte = {};

		IntPtr access_pa = root->emulated_pa;
		IntPtr offset = 0;

		IntPtr ppn_result;
		IntPtr page_size_result;

		int counter = 0; 	// Stores the depth of the pointer-chasing
		int i = 0;		// Stores the page table id

		SubsecondTime pwc_latency = SubsecondTime::Zero();

		while(true) 
		{
#ifdef DEBUG
			log_file << "[Init] Access for address: " << (address >> 12) << std::endl;
			log_file << "[Init] Access with address: " << access_pa << " with offset: " << offset << " with level: " << counter + 1 << " pte valid: " << current_pte.valid << std::endl;
#endif
			// if (current_pte.valid)
			visited_pts.push_back(std::make_tuple(i, counter, access_pa, current_pte.valid));
			if ((counter + 1) == levels) 
			{
				if (!current_pte.valid) 
				{
					if (restart_walk_after_fault)
						os->handle_page_fault(address, core_id, 0);
#ifdef DEBUG
					log_file << "[Init] page fault resolved at PTE for address: " << (address >> 12) << std::endl;
					log_file << std::endl;
#endif
					is_pagefault = true;
					stats.page_faults++;
					if (restart_walk_after_fault)
						goto restart_walk;
					else
						return PTWResult(page_size_result, visited_pts, ppn_result, pwc_latency, is_pagefault);
				}
				else 
				{
					if (count)
						stats.page_size_discovery[current_pte.page_size]++;

					ppn_result = current_pte.ppn;
					page_size_result = m_page_size_list[current_pte.page_size]; 

					// TODO[LVM]: Missprediction
					if (current_pte.vpn != (address >> page_size_result)) {
#ifdef DEBUG
						log_file << "[Init] Error miss prediction with vpn: " << (address >> page_size_result) << " with vpn_tag: " << current_pte.vpn << std::endl;
#endif
						assert(false);
					}
					break;
				}
			}
			else 
			{
				if (!current_me.valid) 
				{
					if (restart_walk_after_fault)
						os->handle_page_fault(address, core_id, 0);

					is_pagefault = true;
					stats.page_faults++;
#ifdef DEBUG
					log_file << "[Init] page fault resolved at model for address: " << (address >> 12) << std::endl;
					log_file << std::endl;
#endif
					if (restart_walk_after_fault)
						goto restart_walk;
					else
						return PTWResult(page_size_result, visited_pts, ppn_result, pwc_latency, is_pagefault);
				}
				else 
				{
					if (current_me.is_leaf) {
						access_pa = current_me.slope * (address >> 12) + current_me.intercept;
						offset = (access_pa - current_me.next_level.pt->emulated_pa) / current_me.slope;
						// offset = (address >> (12)) & 0x7fff;
						// access_pa = current_me.next_level.pt->emulated_pa + offset * 8;
#ifdef DEBUG
						log_file << "[Init] Set page table entry with offset: " << offset << std::endl;
						log_file << std::endl;
#endif
						current_pte = current_me.next_level.pt->entries[offset];
					}
					else {
						access_pa = current_me.slope * (address >> (12 + log2_frame_size_2)) + current_me.intercept;
						offset = (access_pa - current_me.next_level.pt->emulated_pa) / current_me.slope;
						// offset = (address >> (12 + log2_frame_size_2)) & 0x1ffff;
						// access_pa = current_me.next_level.pt->emulated_pa + offset * 16;
#ifdef DEBUG
						log_file << "[Init] Set model entry with offset: " << offset << std::endl;
						log_file << std::endl;
#endif
						current_me = current_me.next_level.model->entries[offset];
					}
					counter++;
				}
			}
		}

#ifdef DEBUG
		log_file << "[Init] Finished walk for address: " << address << std::endl;
		log_file << "[Init] Final physical page number: " << ppn_result << std::endl;
		log_file << "[Init] Final page size: " << page_size_result << std::endl;
		log_file << "[Init] --------------------------------------------" << std::endl;
#endif
		return PTWResult(page_size_result, visited_pts, ppn_result, pwc_latency, is_pagefault);
	}
	
	int PageTableLVM::updatePageTableFrames(IntPtr address, IntPtr core_id, IntPtr ppn, int page_size, std::vector<UInt64> frames)
	{
		ME* current_me = &root->entries[0];
		PTE* current_pte = NULL;

		IntPtr access_pa = root->emulated_pa;
	       	IntPtr log2_frame_size = ceil(log2(m_frame_size));
		IntPtr offset = 0;

		int counter = 0;
		
		MimicOS* os;
		if (is_guest)
			os = Sim()->getMimicOS_VM();
		else
			os = Sim()->getMimicOS();

		if (page_size == 21)
			assert(false);

#ifdef DEBUG
		log_file << "[Update] Updating page table frames for address: " << (address >> 12) << " with ppn: " << ppn << " and page size: " << page_size << std::endl;
		log_file << std::endl;
#endif

		accessedAddresses pagefault_addresses;

		IntPtr mthp_size = pow(2, (page_size - 12));
		for (IntPtr mthp_offset = 0; mthp_offset < mthp_size; mthp_offset++)
		{
			current_me = &root->entries[0];
			current_pte = NULL;

			access_pa = root->emulated_pa;
			log2_frame_size = ceil(log2(m_frame_size));
			offset = 0;
			counter = 0;

			int now_page_size = 12;
			IntPtr now_address = (((address >> page_size) << page_size)) + (mthp_offset << 12);
			IntPtr now_ppn = ppn + mthp_offset;

			while(true) 
			{
#ifdef DEBUG
				log_file << "[Update] Access for address: " << (now_address >> 12) << std::endl;
				log_file << "[Update] Access with address: " << access_pa << " with offset: " << offset << " with level: " << counter + 1 << std::endl;
#endif
				if ((counter + 1) == levels) {
					if (now_page_size == 12) {
						
						current_pte->valid = true;
						current_pte->page_size = (now_page_size == 12) ? 0 : 1;
						current_pte->ppn = now_ppn;
						current_pte->vpn = (now_address >> now_page_size);

						stats.num_page_size[current_pte->page_size]++;


#ifdef DEBUG
						log_file << "[Update] Updating page table enty with ppn: " << now_ppn << " and page size: " << now_page_size << std::endl;
						log_file << std::endl;
#endif
						break;
					}
					else if (now_page_size == 21) {	// TODO[LVM]: Support multiple page size
						assert(false);
					}
				}
				else 
				{
					if (!current_me->valid) 
					{
						if ((counter + 2) == levels) 
						{
							PTFrame *new_pt_frame = new PTFrame;
							stats.allocated_frames++;

							new_pt_frame->entries = new PTE[m_frame_size_2];
							new_pt_frame->emulated_pa = os->getMemoryAllocator()->handle_fine_grained_page_table_allocations(8 * m_frame_size_2);
							for (int i = 0; i < m_frame_size_2; i++)
							{
								new_pt_frame->entries[i].valid = false;
								new_pt_frame->entries[i].page_size = -1;
								new_pt_frame->entries[i].ppn = -1;
								new_pt_frame->entries[i].vpn = -1;
							}

							// TODO[LVM]: Support learning
							current_me->valid = true;
							current_me->is_leaf = true;
							current_me->slope = 8;
							current_me->intercept = new_pt_frame->emulated_pa - 8 * ((now_address >> (12 + log2_frame_size_2)) << log2_frame_size_2);
							current_me->next_level.pt = new_pt_frame;
#ifdef DEBUG
							log_file << "[Update] Updating leaf model entry at level: " << counter + 1 << std::endl;
							log_file << std::endl;
#endif
						}
						else 
						{
							Model *new_model = new Model;
							stats.allocated_frames++;

							new_model->entries = new ME[m_frame_size_1];
							new_model->emulated_pa = os->getMemoryAllocator()->handle_fine_grained_page_table_allocations(16 * m_frame_size_1);
							for (int i = 0; i < m_frame_size_1; i++)
							{
								new_model->entries[i].valid = false;
								new_model->entries[i].is_leaf = false;
								new_model->entries[i].slope = -1;
								new_model->entries[i].intercept = -1;
								new_model->entries[i].next_level.model = NULL;
							}

							// TODO[LVM]: Support learning
							current_me->valid = true;
							current_me->is_leaf = false;
							current_me->slope = 16;
							// current_me->intercept = new_model->emulated_pa - 16 * ((now_address >> (12 + log2_frame_size_1)) << log2_frame_size_1);
							current_me->intercept = new_model->emulated_pa;
							current_me->next_level.model = new_model;
						}
					}

					if (current_me->is_leaf) {
						access_pa = current_me->slope * (now_address >> 12) + current_me->intercept;
						offset = (access_pa - current_me->next_level.pt->emulated_pa) / current_me->slope;
						// offset = (now_address >> (12)) & 0x7fff;
						current_pte = &current_me->next_level.pt->entries[offset];
					}
					else {
						access_pa = current_me->slope * (now_address >> (12 + log2_frame_size_2)) + current_me->intercept;
						offset = (access_pa - current_me->next_level.pt->emulated_pa) / current_me->slope;
						// offset = (now_address >> (12 + log2_frame_size_2)) & 0x1ffff;
						current_me = &current_me->next_level.model->entries[offset];
					}
				}
				counter++;
			}
		}
		return 0;
	}

	// TODO[LVM]
	void PageTableLVM::deletePage(IntPtr address)
	{
#ifdef DEBUG
		log_file << "[RADIX] Deleting page that corresponds to address: " << address << std::endl;
#endif
	}

	IntPtr PageTableLVM::getPhysicalSpace(int size)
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

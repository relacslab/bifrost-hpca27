#include "dpt.h"
#include "pagetable.h"
#include "simulator.h"
#include "physical_memory_allocator.h"
#include "mimicos.h"

// #define DEBUG (1)
namespace ParametricDramDirectoryMSI
{

	/**
	 * @brief Constructor for the PageTableDPT class.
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

	PageTableDPT::PageTableDPT(int core_id, String name, String type, int page_sizes, int *page_size_list, int levels, int frame_size, bool is_guest)
		: PageTable(core_id, name, type, page_sizes, page_size_list, is_guest),
		  m_frame_size(frame_size * 512)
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

		// TODO[DPT]: Num MTFrame entry = 8192
		root = (MTFrame *)malloc(sizeof(MTFrame));
		root->entries = (ME *)malloc(sizeof(ME) * 8192);

		// @hsongara: Get the OS object
		MimicOS* os;
		if (is_guest)
			os = Sim()->getMimicOS_VM();
		else
			os = Sim()->getMimicOS();

		// TODO[DPT]: 512KB, 524288
		root->emulated_ppn = os->getMemoryAllocator()->handle_page_table_allocations(524288);
#ifdef DEBUG
		log_file << "Root frame: " << root << std::endl;
#endif

		// TODO[DPT]: Num MTFrame entry = 8192
		for (int i = 0; i < 8192; i++)
		{
			root->entries[i].valid = false;
			// root->entries[i].vpn_tag = -1;
			for (int j = 0; j < 64; j++) {
				root->entries[i].step[j] = -1;
				root->entries[i].stride[j] = -1;
				root->entries[i].next_level[j] = NULL;
			}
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

	PTWResult PageTableDPT::initializeWalk(IntPtr address, bool count, bool is_prefetch, bool restart_walk_after_fault)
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
		accessedAddresses visited_pts; 

	restart_walk: 
		MTFrame *MTF = root;
		PTFrame *PTF = NULL;

		IntPtr mt_offset = (address >> 27) & ((1ULL << 13) - 1);        // 13bit
		IntPtr me_offset = (address >> 21) & ((1ULL << 6) - 1);         // 3bit 
		IntPtr pt_offset = (address >> 12) & ((1ULL << 9) - 1);         // 9bit
		// IntPtr pg_offset = (address >> 0)  & ((1ULL << 12) - 1);        // 12bit

		IntPtr ppn_result;
		IntPtr page_size_result;

		int counter = 0; // Stores the depth of the pointer-chasing
		int i = 0;		 // Stores the page table id

		SubsecondTime pwc_latency = SubsecondTime::Zero();


		// TODO[DPT] : 1. Get Page Table Frame
			
		// TODO[DPT] : Access Metadata table entry
#ifdef DEBUG
		log_file << "[RADIX] Accessing Metadata Table address: " << MTF << " with offset: " << mt_offset << std::endl;
#endif
		visited_pts.push_back(std::make_tuple(i, counter, (IntPtr)(MTF->emulated_ppn * 4096 + mt_offset * 64), false));
#ifdef DEBUG
		log_file << "[RADIX] Pushed in visited: " << i << " " << counter << " " << (IntPtr)(MTF->emulated_ppn * 4096 + mt_offset * 64) << " " << false << std::endl;
#endif
		
		// Page table is allocated
		if ((MTF->entries[mt_offset].valid) & (MTF->entries[mt_offset].step[me_offset] != -1))
		{
			/*
			if (MTF->entries[mt_offset].vpn_tag != (address >> 27))
				assert(false);
			*/

			// TODO[DPT] : Get Page Table Frame
			PTF = MTF->entries[mt_offset].next_level[me_offset];
			counter++;
		}
		// Page table is not allocated
		else 
		{
			if (restart_walk_after_fault)
				os->handle_page_fault(address, core_id, getMaxLevel());

			is_pagefault = true;

			stats.page_faults++;
#ifdef DEBUG
			log_file << "[PAGE FAULT RESOLVED] for address: " << (address >> 12) << std::endl;
			log_file << std::endl;
#endif
			if (restart_walk_after_fault)
				goto restart_walk;
			else
				return PTWResult(page_size_result, visited_pts, ppn_result, pwc_latency, is_pagefault);

		}
		
		// TODO[DPT] : 2. Get PPN

		// TODO[DPT] : Access Page table entry
#ifdef DEBUG
		log_file << "[RADIX] Accessing Page Table address: " << PTF << " with offset: " << pt_offset << std::endl;
#endif
		visited_pts.push_back(std::make_tuple(i, counter, (IntPtr)(PTF->emulated_ppn * 4096 + pt_offset * 8), PTF->entries[pt_offset].valid));
#ifdef DEBUG
		log_file << "[RADIX] Pushed in visited: " << i << " " << counter << " " << (IntPtr)(PTF_frame->emulated_ppn * 4096 + mt_offset * 8) << " " << (PTF_frame->entries[offset].valid);
#endif

		// PTE is allocated
		if (PTF->entries[pt_offset].valid)
		{
			stats.page_size_discovery[0]++;

			ppn_result = PTF->entries[pt_offset].ppn;
			page_size_result = m_page_size_list[0]; 
		}
		// PTE is not allocated
		else
		{
			if (restart_walk_after_fault)
				os->handle_page_fault(address, core_id, getMaxLevel());

			is_pagefault = true;

			stats.page_faults++;
#ifdef DEBUG
			log_file << "[PAGE FAULT RESOLVED] for address: " << (address >> 12) << std::endl;
			log_file << std::endl;
#endif
			if (restart_walk_after_fault)
				goto restart_walk;
			else
				return PTWResult(page_size_result, visited_pts, ppn_result, pwc_latency, is_pagefault);

		}
		
#ifdef DEBUG
		log_file << "[RADIX] Finished walk for address: " << address << std::endl;
		log_file << "[RADIX] Final physical page number: " << ppn_result << std::endl;
		log_file << "[RADIX] Final page size: " << page_size_result << std::endl;
		log_file << "[RADIX] --------------------------------------------" << std::endl;
#endif

		return PTWResult(page_size_result, visited_pts, ppn_result, pwc_latency, is_pagefault);
	}
	
	int PageTableDPT::updatePageTableFrames(IntPtr address, IntPtr core_id, IntPtr ppn, int page_size, std::vector<UInt64> frames)
	{
		MimicOS* os;
		if (is_guest)
			os = Sim()->getMimicOS_VM();
		else
			os = Sim()->getMimicOS();
		
		MTFrame *MTF = root;
		PTFrame *PTF = NULL;

		IntPtr total_mthp_offset = pow(2, (page_size - 12));
		for (IntPtr mthp_offset = 0; mthp_offset < total_mthp_offset; mthp_offset++) 
		{
			IntPtr now_address = ((address >> page_size) << page_size) + (mthp_offset << 12);
			IntPtr now_ppn = ppn + mthp_offset;

			IntPtr mt_offset = (now_address >> 27) & ((1ULL << 13) - 1);		// 24bit
			IntPtr me_offset = (now_address >> 21) & ((1ULL << 6) - 1);		// 3bit 
			IntPtr pt_offset = (now_address >> 12) & ((1ULL << 9) - 1);		// 9bit
			// IntPtr pg_offset = (now_address >> 0)  & ((1ULL << 12) - 1); 	// 12bit

#ifdef DEBUG
			log_file << "[RADIX] Updating page table frames for address: " << now_address << " with ppn: " << ppn << " and page size: " << page_size << std::endl;
			log_file << "[RADIX] Accessing MT with offset: " << mt_offset << std::endl;
#endif

			// TODO[DPT] : Get Page Table Frame
			// Page Table is allocated 
			if ((MTF->entries[mt_offset].valid) & (MTF->entries[mt_offset].step[me_offset] != -1))
			{
#ifdef DEBUG
				log_file << "[RADIX] There is page table with mt_offset: " << mt_offset << std::endl;
#endif
				/*
				if (MTF->entries[mt_offset].vpn_tag != (address >> 27))
					assert(false);
				*/

				// TODO[DPT] : Get Page Table Frame
				PTF = MTF->entries[mt_offset].next_level[me_offset];
			}
			// Page Table is not allocated
			else
			{
#ifdef DEBUG
				log_file << "[RADIX] Allocate page table with mt_offset: " << mt_offset << " with me_offset: " << me_offset << std::endl;
#endif
				PTFrame *new_pt_frame = new PTFrame;
				stats.allocated_frames++;

				new_pt_frame->entries = new PTE[512];
					
				if (!(MTF->entries[mt_offset].valid)) {
					MTF->entries[mt_offset].valid = true;
					// MTF->entries[mt_offset].vpn_tag = (address >> 27);  
				}

				// TODO[DPT] : allocate Page Table by allocator 
				IntPtr pt_ppn = os->getMemoryAllocator()->allocate(4096, ((now_address >> 21) << 21), core_id, true).first;
				IntPtr hash_value = hashFunction(now_address >> 21, m_frame_size);	
				IntPtr diff = pt_ppn - hash_value;

				// TODO[DPT] : update step and stried py ppn
				MTF->entries[mt_offset].step[me_offset] = (diff >= (1ULL << 18)) ? 3 : (diff >= (1ULL << 9))  ? 2 : 1;
				MTF->entries[mt_offset].stride[me_offset] = (diff >= (1ULL << 18)) ? (diff >> 18) : (diff >= (1ULL << 9))  ? (diff >> 9) : (diff >> 0);
				MTF->entries[mt_offset].next_level[me_offset] = new_pt_frame;
				MTF->entries[mt_offset].next_level[me_offset]->emulated_ppn = pt_ppn;

				// TODO[DPT] : Get Page Table Frame
				PTF = new_pt_frame;
			}

#ifdef DEBUG
			log_file << "[RADIX] Find page table: " << PTF << " with me_offset: " << me_offset << std::endl;
			log_file << "[RADIX] Allocate page table entry with pt_offset: " << pt_offset << std::endl;
#endif

			// TODO[DPT] : Update Page Table Entry
			PTF->entries[pt_offset].valid = true;
			PTF->entries[pt_offset].ppn = now_ppn;
			stats.num_page_size[0]++;
		}
					
		return 0;
	}

	void PageTableDPT::deletePage(IntPtr address)
	{

#ifdef DEBUG
		log_file << "[RADIX] Deleting page that corresponds to address: " << address << std::endl;
#endif
		MTFrame *MTF = root;
		PTFrame *PTF = NULL;

		IntPtr mt_offset = (address >> 27) & ((1ULL << 13) - 1);        // 24bit
		IntPtr me_offset = (address >> 21) & ((1ULL << 6) - 1);         // 3bit 
		IntPtr pt_offset = (address >> 12) & ((1ULL << 9) - 1);         // 9bit
		// IntPtr pg_offset = (address >> 0)  & ((1ULL << 12) - 1);        // 12bit


		// TODO[DPT] : 1. Get Page Table Frame
		/*
		if (MTF->entries[mt_offset].vpn_tag != (address >> 27))
			assert(false);
		*/
		
		PTF = MTF->entries[mt_offset].next_level[me_offset];

		// TODO[DPT] : 2. Invalid PTE
		PTF->entries[pt_offset].valid = false;
		PTF->entries[pt_offset].ppn = -1;
	}

	/**
	 * @brief Allocates physical space for the page table.
	 *
	 * @param size The size of the physical space to allocate.
	 * @return IntPtr The physical address of the allocated space.
	 */
	IntPtr PageTableDPT::getPhysicalSpace(int size)
	{
		// We directly ask it from the VirtuOS
		MimicOS* os;
		if (is_guest)
			os = Sim()->getMimicOS_VM();
		else
			os = Sim()->getMimicOS();
		
		return os->getMemoryAllocator()->handle_page_table_allocations(size);
	}

	// TODO[DPT] : Return the ppn of the page table
	IntPtr PageTableDPT::hashFunction(IntPtr address, int table_size)
	{
		IntPtr result = CityHash64((const char *)&address, 8) % table_size;
		return result;
	}
}

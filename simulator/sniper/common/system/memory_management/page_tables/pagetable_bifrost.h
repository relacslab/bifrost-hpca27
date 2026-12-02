
#pragma once
#include "pagetable.h"
#include <numeric>
#include <vector>

namespace ParametricDramDirectoryMSI
{

	class PageTableBifrost : public PageTable
	{

	private:
		struct PTFrame;

		struct PTE
		{
			bool valid;		// Valid bit
			IntPtr ppn;		// Physical page number
			bool c_bit;		// TODO[Bifrost] : Coalesce Bit
			bool c_bit_14;		// TODO[Bifrost] : Coalesce Bit
			bool c_bit_16;		// TODO[Bifrost] : Coalesce Bit
			bool c_bit_t[9];	// TODO[Bifrost] : Coalesce Bit For TLB Coalescing
		};
		
		struct PDE
		{
			int aps_bit; 		// TODO[Bifrost] : Additional Page Size Bit, [0, 6] = [4KB, 256KB]
			bool pr_bit[32];	// TODO[Bifrost] : Packing Region Bit
			PTFrame *next_level;
		};

		struct PTEntry
		{
			bool is_pte;	// Whether the entry is a PTE or a pointer to the next level of the page table
			union
			{
				PTE translation;
				PDE directory;	// TODO[Bifrost] : Add metadata in pde
			} data;	// Stores whether the entry is a PTE or a pointer to the next level of the page table
		};

		struct PTFrame
		{
			PTEntry *entries;	// 512 entries, 4KB page table frames
			IntPtr emulated_ppn;	// Address of the frame in the physical memory (this is emulated)
		};

		typedef struct PTFrame PT;

		PT *root;		// Root of the radix tree
		int m_frame_size;	// Size of the frame in bytes
		int levels;		// Number of levels in the radix tree
		int default_aps;	// TODO[Bifrost] : Init aps value
		bool selection_aps;	// TODO[Bifrost] : Use changing aps value
		double free_page_ratio;	// TODO[Biforst] : Free page ratio
		
		// We use 3 page walk caches, one for the first three levels of the radix tree

		std::ofstream log_file; // Log file for the page table
		std::string log_file_name;

		struct Stats
		{
			UInt64 page_table_walks;
			UInt64 ptw_num_cache_accesses;		// Number of cache accesses for page table walks
			UInt64 pf_num_cache_accesses;  		// Number of cache accesses for page faults
			UInt64 page_faults;
			UInt64 allocated_frames;		// Number of frames allocated for the page table
			// TODO[Bifrost] : Accumulated over every scan_pt_for_aps call
			UInt64 num_scanned_entry;			// Number of entries scanned
			UInt64 average_scanned_entry;		// Average number of entries scanned per scan_pt_for_aps call
			UInt64 num_invalidated_entry;		// Number of entries invalidated (valid 1->0)
			UInt64 average_invalidated_entry;	// Average number of entries invalidated per scan_pt_for_aps call
			// TODO[Bifrost] : Recounted from the page table at the end of every scan (final state)
			UInt64 final_total_pte;			// Number of mapped 4KB PTEs
			UInt64 final_coalesced_pte;		// Number of PTEs included in coalesced entries
			UInt64 final_packed_pte;		// Number of PTEs included in packed entries (packed entries are included in coalesced entries)
			UInt64 num_updated_entry;			// Number of entries updated (PDE and L1 entries)
			UInt64 average_updated_entry;		// Average number of entries updated per scan_pt_for_aps call

			UInt64 *page_size_discovery; 		// Number of times each page size is discovered
			UInt64 *page_size_discovery_coalescing;	// TODO[Bifrost] : Number of times each coalescing page is discovered
			UInt64 *page_size_discovery_packing; 	// TODO[Bifrost] : Number of times each packing page is discovered

			UInt64 *num_page_size; 			// Number of each base page
			UInt64 *num_page_size_coalescing; 	// TODO[Bifrost] : Number of each coalesced base page
			UInt64 *num_page_size_packing; 		// TODO[Bifrost] : Number of each packed base page
			
			// UInt64 num_served_entry;		// Number of frames allocated for the page table
			// UInt64 served_entry_coverage;		// Number of frames allocated for the page table
		} stats;
		
		IntPtr get_coalesced_offset(IntPtr offset, IntPtr previous_offset, int aps_value);			// TODO[Bifrost] : For coalescing
		bool check_coalescing(PTFrame *current_frame, IntPtr offset, int aps_value);				// TODO[Bifrost] : For coalescing	
		void do_coalescing(PTFrame *current_frame, IntPtr offset, IntPtr previous_offset, int aps_value);	// TODO[Bifrost] : For coalescing	
		void undo_coalescing(PTFrame *current_frame, IntPtr offset, IntPtr previous_offset, int aps_value);	// TODO[Bifrost] : For coalescing	

		IntPtr get_packed_offset(IntPtr offset, IntPtr previous_offset, int aps_value);								// TODO[Bifrost] : For packing
		bool check_packing(PTFrame *current_frame, IntPtr offset, IntPtr previous_offset, int aps_value);					// TODO[Bifrost] : For packingg
		void do_packing(PTFrame *current_frame, IntPtr current_offset, PTFrame *previous_frame, IntPtr previous_offset, int aps_value);		// TODO[Bifrost] : For packing
		void undo_packing(PTFrame *current_frame, IntPtr current_offset, PTFrame *previous_frame, IntPtr previous_offset, int aps_value);	// TODO[Bifrost] : For packing

		int count_cache_block_for_bifrost(PTFrame *current_frame, int aps_value);			//TODO[Bifrost] : Count # of valid cache block 
		void select_pt_aps(PTFrame *current_frame, PTFrame *previous_frame, IntPtr previous_offset);	//TODO[Bifrost] : Select APS of page table
		void scan_pt_for_aps(PTFrame *current_frame, int level);					//TODO[Bifrost] : Scan page table to select aps

		void delete_huge_page(PTFrame *previous_frame, IntPtr previous_offset);				//TODO[Bifrost] : Select APS of page table
		void delete_base_page(PTFrame *current_frame, PTFrame *previous_frame, IntPtr previous_offset);	//TODO[Bifrost] : Select APS of page table
		void scan_pt_for_delete(PTFrame *current_frame, int level);					//TODO[Bifrost] : Scan page table to select aps
		UInt64 m_scan_coalescing_ptes = 0;									//TODO[Bifrost] : Recount of PTEs in coalesced entries (one scan)
		UInt64 m_scan_total_ptes = 0;										//TODO[Bifrost] : Recount of mapped 4KB PTEs (one scan)
		UInt64 m_scan_packing_ptes = 0;										//TODO[Bifrost] : Recount of PTEs in packed entries (one scan)
		std::vector<UInt64> m_scanned_entry_history;							//TODO[Bifrost] : Entries scanned in each scan_pt_for_aps call
		std::vector<UInt64> m_updated_entry_history;							//TODO[Bifrost] : Entries updated in each scan_pt_for_aps call
		std::vector<UInt64> m_invalidated_entry_history;						//TODO[Bifrost] : Entries invalidated in each scan_pt_for_aps call
	public:
		PageTableBifrost(int core_id, String name, String type, int page_sizes, int *page_size_list, int levels, int frame_size, bool is_guest = false, int default_aps = 0, bool selection_aps = false, double free_page_ratio = 0.000);
		PTWResult initializeWalk(IntPtr address, bool count, bool is_prefetch = false, bool restart_walk = false);
		int updatePageTableFrames(IntPtr address, IntPtr core_id, IntPtr ppn, int page_size, std::vector<UInt64> frames);
		void deletePage(IntPtr address);
		IntPtr getPhysicalSpace(int size);
		String getType() { return "radix"; };
		int getMaxLevel() { return levels; };
		void scan_pt() { 
			if (free_page_ratio) scan_pt_for_delete(root, levels); 		//TODO[Bifrost] : Delete page at free_page 
			if (selection_aps) {
				UInt64 before = stats.num_scanned_entry;
				UInt64 before_updated = stats.num_updated_entry;
				UInt64 before_invalidated = stats.num_invalidated_entry;
				m_scan_coalescing_ptes = 0;		//TODO[Bifrost] : Recount coalesced / packed PTEs in this scan
				m_scan_packing_ptes = 0;
				m_scan_total_ptes = 0;
				scan_pt_for_aps(root, levels); 		//TODO[Bifrost] : Select APS of all page table
				stats.final_coalesced_pte = m_scan_coalescing_ptes;		//TODO[Bifrost] : Store the recounted final state
				stats.final_packed_pte = m_scan_packing_ptes;
				stats.final_total_pte = m_scan_total_ptes;
				m_scanned_entry_history.push_back(stats.num_scanned_entry - before);
				stats.average_scanned_entry = std::accumulate(m_scanned_entry_history.begin(), m_scanned_entry_history.end(), (UInt64)0) / m_scanned_entry_history.size();
				m_updated_entry_history.push_back(stats.num_updated_entry - before_updated);
				stats.average_updated_entry = std::accumulate(m_updated_entry_history.begin(), m_updated_entry_history.end(), (UInt64)0) / m_updated_entry_history.size();
				m_invalidated_entry_history.push_back(stats.num_invalidated_entry - before_invalidated);
				stats.average_invalidated_entry = std::accumulate(m_invalidated_entry_history.begin(), m_invalidated_entry_history.end(), (UInt64)0) / m_invalidated_entry_history.size();
			}
		};				
	};
}

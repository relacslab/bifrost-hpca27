
#pragma once
#include "pagetable.h"

namespace ParametricDramDirectoryMSI
{

	class PageTableAnchor : public PageTable
	{

	private:
		struct PTFrame;

		struct PTE
		{
			bool valid;	// Valid bit
			IntPtr ppn;	// Physical page number
			bool c_bit;	// TODO[Bifrost] : Coalesce Bit
			int contiguity;	// TODO[Anchor] : Contiguity Size
		};
		
		struct PDE
		{
			int aps_bit; 	// TODO[Bifrost] : Additional Page Size Bit, [0, 6] = [4KB, 256KB]
			bool pr_bit[8];	// TODO[Bifrost] : Packing Region Bit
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
		int default_aps;	// TOD[Bifrost] : Init aps value
		bool selection_aps;	// TOD[Bifrost] : Use changing aps value
		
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

			UInt64 *page_size_discovery; 		// Number of times each page size is discovered
			UInt64 *page_size_discovery_coalescing;	// TODO[Bifrost] : Number of times each coalescing page is discovered
			UInt64 *page_size_discovery_packing; 	// TODO[Bifrost] : Number of times each packing page is discovered

			UInt64 *num_page_size; 			// Number of each base page
			UInt64 *num_page_size_coalescing; 	// TODO[Bifrost] : Number of each coalesced base page
			UInt64 *num_page_size_packing; 		// TODO[Bifrost] : Number of each packed base page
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

		uint64_t count_tlb_entry_for_anchor(PTFrame *current_frame, int anchor_distance);		//TODO[Anchor] : Count # of tlb entry
		void set_anchor(PTFrame *current_frame, int anchor_distance);					//TODO[Anchor] : Set contiguity
		std::array<uint64_t, 9> scan_pt_for_anchor(PTFrame *current_frame, int level);			//TODO[Anchor] : Scan page table to select contiguity
		void scan_pt_for_anchor_set(PTFrame *current_frame, int level, int anchor_distance);		//TODO[Anchor] : Scan page table to set contiguity

	public:
		PageTableAnchor(int core_id, String name, String type, int page_sizes, int *page_size_list, int levels, int frame_size, bool is_guest = false, int default_aps = 0, bool selection_aps = false);
		PTWResult initializeWalk(IntPtr address, bool count, bool is_prefetch = false, bool restart_walk = false);
		int updatePageTableFrames(IntPtr address, IntPtr core_id, IntPtr ppn, int page_size, std::vector<UInt64> frames);
		void deletePage(IntPtr address);
		IntPtr getPhysicalSpace(int size);
		String getType() { return "anchor"; };
		int getMaxLevel() { return levels; };
		//void scan_pt() { if (selection_aps) scan_pt_for_aps(root, levels); };	//TODO[Bifrost] : Select and set APS of all page table
		void scan_pt();								//TODO[Anchor] : Select and set Contiguity 
	};
}

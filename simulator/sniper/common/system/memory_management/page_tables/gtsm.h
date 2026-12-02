
#pragma once
#include "pagetable.h"

namespace ParametricDramDirectoryMSI
{

	class PageTableGtsm : public PageTable
	{

	private:
		struct PTFrame;

		struct PTE
		{
			bool valid;		// Valid bit
			IntPtr ppn;		// Physical page number
		};
		
		struct PDE
		{
			PTFrame *next_level;
		};
		
		// TODO[GTSM] : Block selection bitmap
		struct BSB
		{
			bool block_selection_bitmap[64];
		};

		struct PTEntry
		{
			bool is_pte;	// Whether the entry is a PTE or a pointer to the next level of the page table
			union
			{
				PTE translation;
				PDE directory;	// TODO[Bifrost] : Add metadata in pde
				BSB bitmap;	// TODO[GTSM] : Add Block selection bitmap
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
			UInt64 *page_size_discovery; 		// Number of times each page size is discovered
			UInt64 *num_page_size; 			// Number of each base page
		} stats;
		
		void delete_huge_page(PTFrame *previous_frame, IntPtr previous_offset);				//TODO[Bifrost] : Select APS of page table
		void delete_base_page(PTFrame *current_frame, PTFrame *previous_frame, IntPtr previous_offset);	//TODO[Bifrost] : Select APS of page table
		void scan_pt_for_delete(PTFrame *current_frame, int level);					//TODO[Bifrost] : Scan page table to select aps
	public:
		PageTableGtsm(int core_id, String name, String type, int page_sizes, int *page_size_list, int levels, int frame_size, bool is_guest = false, double free_page_ratio = 0.000);
		PTWResult initializeWalk(IntPtr address, bool count, bool is_prefetch = false, bool restart_walk = false);
		int updatePageTableFrames(IntPtr address, IntPtr core_id, IntPtr ppn, int page_size, std::vector<UInt64> frames);
		void deletePage(IntPtr address);
		IntPtr getPhysicalSpace(int size);
		String getType() { return "radix"; };
		int getMaxLevel() { return levels; };
		void scan_pt() { 
			if (free_page_ratio) scan_pt_for_delete(root, levels); 		//TODO[Bifrost] : Delete page at free_page 
		};				
	};
}

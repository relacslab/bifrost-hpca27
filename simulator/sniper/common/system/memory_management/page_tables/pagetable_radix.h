
#pragma once
#include "pagetable.h"

namespace ParametricDramDirectoryMSI
{

	class PageTableRadix : public PageTable
	{

	private:
		struct PTFrame;

		struct PTE
		{
			bool valid; // Valid bit
			IntPtr ppn; // Physical page number
			bool is_coalescing; // TODO[ABC_mTHP] : Coalescing bit
			bool is_pt_reordering; // TODO[ABC_reordering] : Block Coalescing bit
		};

		struct PTEntry
		{
			bool is_pte; // Whether the entry is a PTE or a pointer to the next level of the page table
			// TODO[ABC_reordering] : Whether block coalescing occured at the next-level offset 
			// MAX Size is 64 = (512 / (4 * 8)) (not use all, really used value is determined by ro_bits)
			bool is_pt_reordering[64]; 
			union
			{
				PTE translation;
				PTFrame *next_level;
			} data; // Stores whether the entry is a PTE or a pointer to the next level of the page table
		};

		struct PTFrame
		{
			PTEntry *entries;	 // 512 entries, 4KB page table frames
			IntPtr emulated_ppn; // Address of the frame in the physical memory (this is emulated)
		};

		typedef struct PTFrame PT;

		PT *root;		  // Root of the radix tree
		int m_frame_size; // Size of the frame in bytes
		int levels;		  // Number of levels in the radix tree
		
		// TODO[ABC_tlb_coalescing] : add huge page info
		bool use_hugepage;

		// TODO[ABC_tlb_coalescing] : add coalescing info
		bool use_coalescing;
		int coalescing_factor;
		int tlb_coalescing_factor;
		
		// TODO[ABC_reordering] : add reordering info
		bool use_reordering;
		
		// TODO[ABC_block_coalescing] : add block coalescing info
		bool use_bcoalescing;
		
		// TODO[ABC_ablock_coalescing] : add ablock coalescing info
		int use_abcoalescing;
		
		// TODO[ABC_sm_rg] : # of reordering bits
		int ro_bits;
		int sm_factor;
		bool is_merge;
		
		// TODO[ABC] : PTE INCREASE
		bool use_pte_increase;
		bool use_agile;
		
		// TODO[ABC_coalescing_access] : coalescing access
		bool use_coalescing_access;
		bool use_packing_access;

		// We use 3 page walk caches, one for the first three levels of the radix tree

		std::ofstream log_file; // Log file for the page table
		std::string log_file_name;

		struct Stats
		{
			UInt64 page_table_walks;
			UInt64 ptw_num_cache_accesses; // Number of cache accesses for page table walks
			UInt64 pf_num_cache_accesses;  // Number of cache accesses for page faults
			UInt64 page_faults;
			UInt64 *page_size_discovery; // Number of times each page size is discovered
			UInt64 allocated_frames;	 // Number of frames allocated for the page table

			// TODO[ABC_tlb_coalescing] : coalescing_page_size is included in page_size
			// Number of times each coalescing page size is discovered
			UInt64 *coalescing_page_size_discovery; 
			// TODO[ABC_reordering] : reordering_page_size is included in coalescing_page_size
			// Number of times each reordering page size is discovered
			UInt64 *reordering_page_size_discovery; 

			// TODO[ABC_tlb_coalescing] : Assume the pages are never deleted (be included in)
			UInt64 *num_page_size; // Number of each base page
			UInt64 *num_coalescing_page_size; // Number of each coalescing base page
			// TODO[ABC_reordering]
			UInt64 *num_reordering_page_size; // Number of each reordering base page
		} stats;
		
		// TODO[ABC_tlb_coalescing] : check coalescing
		bool check_coalescing(PTFrame *current_frame, IntPtr offset, IntPtr page_size = 1);
		// TODO[ABC_tlb_coalescing] : do coalescing
		void do_coalescing(PTFrame *current_frame, IntPtr offset, int level);
		// TODO[ABC_reordering] : check reordering
		bool sm_check_reordering(PTFrame *current_frame, IntPtr offset);
		// TODO[ABC_reordering] : do reordering
		void do_reordering(PTFrame *current_frame, PTFrame *previous_frame, IntPtr current_offset, IntPtr previous_offset, int level, int split_factor, bool is_undo);
		
		// TODO[ABC_sm_rg] : add split_factor for split_rg
		int check_rb(PTFrame *previous_frame, IntPtr previous_offset, IntPtr current_offset);
		int check_rb_split(PTFrame *previous_frame, IntPtr previous_offset, IntPtr current_offset);
		void undo_reordering(PTFrame *current_frame, PTFrame *previous_frame, IntPtr current_offset, IntPtr previous_offset, int level);
		void sm_do_reordering(PTFrame *current_frame, PTFrame *previous_frame, IntPtr current_offset, IntPtr previous_offset, int level);
	public:
		// TODO[ABC_tlb_coalescing] : add coalescing info
		PageTableRadix(int core_id, String name, String type, int page_sizes, int *page_size_list, int levels, int frame_size, bool is_guest = false, bool use_hugepage = true, bool use_coalescing = false, int coalescing_factor = 8, int tlb_coalescing_factor = 8, bool use_reordering = false, bool use_bcoalescing = false, int use_abcoalescing = 0, int ro_bits = 8, bool use_pte_increase = false, bool use_agile = false, bool use_coalescing_access = false, bool use_packing_access = false);
		PTWResult initializeWalk(IntPtr address, bool count, bool is_prefetch = false, bool restart_walk = false);
		// TODO[ABC_agile_tlb] : get ptw result in same cache block
		FreePTWResults initializeFreeWalk(IntPtr address, bool count, bool is_prefetch = false, bool restart_walk = false);
		int updatePageTableFrames(IntPtr address, IntPtr core_id, IntPtr ppn, int page_size, std::vector<UInt64> frames);
		void deletePage(IntPtr address);
		IntPtr getPhysicalSpace(int size);
		String getType() { return "radix"; };
		int getMaxLevel() { return levels; };
	};
}

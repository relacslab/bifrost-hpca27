
#pragma once
#include "pagetable.h"

namespace ParametricDramDirectoryMSI
{

	class FlattenPageTableRadix : public PageTable
	{

	private:
		struct PTFrame;

		struct PTE
		{
			bool valid; // Valid bit
			IntPtr ppn; // Physical page number
			bool is_coalescing; // TODO[ABC_mTHP] : Coalescing bit
		};

		struct PTEntry
		{
			bool is_pte; // Whether the entry is a PTE or a pointer to the next level of the page table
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
		
		// TODO[ABC_tlb_coalescing] : add coalescing info
		bool use_coalescing;
		int coalescing_factor;
		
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

			// TODO[ABC_tlb_coalescing] : Assume the pages are never deleted (be included in)
			UInt64 *num_page_size; // Number of each base page
			UInt64 *num_coalescing_page_size; // Number of each coalescing base page
		} stats;
		
		// TODO[ABC_tlb_coalescing] : check coalescing
		bool check_coalescing(PTFrame *current_frame, IntPtr offset);
		// TODO[ABC_tlb_coalescing] : do coalescing
		void do_coalescing(PTFrame *current_frame, IntPtr offset, int level);

	public:
		// TODO[ABC_tlb_coalescing] : add coalescing info
		FlattenPageTableRadix(int core_id, String name, String type, int page_sizes, int *page_size_list, int levels, int frame_size, bool is_guest = false, bool use_coalescing = false, int coalescing_factor = 8);
		PTWResult initializeWalk(IntPtr address, bool count, bool is_prefetch = false, bool restart_walk = false);
		int updatePageTableFrames(IntPtr address, IntPtr core_id, IntPtr ppn, int page_size, std::vector<UInt64> frames);
		void deletePage(IntPtr address);
		IntPtr getPhysicalSpace(int size);
		String getType() { return "flatten_page_table"; };
		int getMaxLevel() { return levels - 1 + m_frame_size; };
	};
}

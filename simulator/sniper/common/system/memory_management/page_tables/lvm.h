
#pragma once
#include "pagetable.h"

namespace ParametricDramDirectoryMSI
{

	class PageTableLVM : public PageTable
	{
	private:
		struct Model;
		struct PTFrame;

		struct ME
		{
			bool valid; 		// Valid bit
			bool is_leaf;		// Check leaf entry
			int64_t slope; 		// PA = (slope) * VA + intercept 
			int64_t intercept; 	// PA = (slope) * VA + intercept 

			union
			{
				Model *model;	// For internel
				PTFrame *pt;	// For leaf
			} next_level;
		};

		struct Model
		{
			ME *entries;	 	// Model entry
			IntPtr emulated_pa; 	
		};
		
		struct PTE
		{
			bool valid; 		// Valid bit
			IntPtr page_size; 	// 4KB(0), 2MB(1)
			IntPtr ppn; 		// Physical page number
			IntPtr vpn; 		// Virtual page number tag
		};

		struct PTFrame
		{
			PTE *entries;	 	// Page table entry
			IntPtr emulated_pa; 	
		};

		Model *root;			// Model Entry (Depth = 0)

		int m_frame_size; 	  	// number of entries in model / page table (262144)
		int levels;		  	// depth from root me to pte (3)
		
		int m_frame_size_1 = 2097152; 	  	
		int log2_frame_size_1 = 21;

		int m_frame_size_2 = 32768; 	  	
		int log2_frame_size_2 = 15;
		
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
			UInt64 *num_page_size;

		} stats;
		
	public:
		PageTableLVM(int core_id, String name, String type, int page_sizes, int *page_size_list, int levels, int frame_size, bool is_guest = false);
		PTWResult initializeWalk(IntPtr address, bool count, bool is_prefetch = false, bool restart_walk = false);
		int updatePageTableFrames(IntPtr address, IntPtr core_id, IntPtr ppn, int page_size, std::vector<UInt64> frames);
		void deletePage(IntPtr address);
		IntPtr getPhysicalSpace(int size);
		String getType() { return "radix"; };
		int getMaxLevel() { return levels; };
	};
}

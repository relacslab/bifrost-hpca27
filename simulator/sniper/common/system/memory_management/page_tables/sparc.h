
#pragma once
#include "pagetable.h"
#include "city.h"

namespace ParametricDramDirectoryMSI
{

	class PageTableSPARC : public PageTable
	{

	private:
		struct PTFrame;

		// Size: 8Byte
		struct PTEntry
		{
			IntPtr ppn; 		// Physical page number
			bool valid;
		};

		// Size: 96Byte
		struct PTFrame
		{
			IntPtr emulated_ppn; 	// Address of the frame in the physical memory (this is emulated)
			PTFrame *next_level;	// Next PTFrame for open-hashing
			IntPtr tag; 		// Virtual page tag
			IntPtr page_size;	// (0, 8KB) (1, 64KB)
			PTEntry *entries;	// 8 entries
		};

		// Size: 8Byte
		struct HPTEntry
		{
			PTFrame *next_level;	// Next PTFrame for open-hashing
		};
		
		struct HPTFrame
		{
			IntPtr emulated_ppn; 	// Address of hash page talbe in the physical memory (this is emulated)
			HPTEntry *entries;	// Next PTFrame for open-hashing
		};

		int m_frame_size; 	  	// Size of the frame in bytes
		int m_tsb_size; 	  	// Size of the frame in bytes

		HPTFrame *root;			// Root of the hash page talbe 
						// Hash page table has m_frame_size bin

		std::ofstream log_file; // Log file for the page table
		std::string log_file_name;

		struct Stats
		{
			UInt64 page_table_walks;
			UInt64 ptw_num_cache_accesses; 	// Number of cache accesses for page table walks
			UInt64 pf_num_cache_accesses;  	// Number of cache accesses for page faults
			UInt64 page_faults;
			UInt64 *page_size_discovery; 	// Number of times each page size is discovered
			UInt64 allocated_frames;	// Number of frames allocated for the page table
			UInt64 *num_page_size;
		} stats;
		
	public:
		PageTableSPARC(int core_id, String name, String type, int page_sizes, int *page_size_list, int frame_size, bool is_guest = false);

		IntPtr hashFunction(IntPtr address, int table_size);
		
		PTWResult initializeWalk(IntPtr address, bool count, bool is_prefetch = false, bool restart_walk = false);
		
		int updatePageTableFrames(IntPtr address, IntPtr core_id, IntPtr ppn, int page_size, std::vector<UInt64> frames);

		void deletePage(IntPtr address);
		IntPtr getPhysicalSpace(int size);
		String getType() { return "sparc"; };
		int getMaxLevel() { return 0; };
	};
}

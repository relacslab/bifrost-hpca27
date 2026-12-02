
#pragma once
#include "pagetable.h"
#include "city.h"

namespace ParametricDramDirectoryMSI
{

	class PageTableDPT : public PageTable
	{

	private:
		struct PTE			// 8 Byte, cover 4 KB
		{
			bool valid; 		// Valid bit
			IntPtr ppn;		// PPN
		};

		struct PTFrame			// 2 MB, cover 2 MB
		{
			PTE 	*entries;	// 512 entries
			IntPtr	emulated_ppn;	// Address of the page table
		};
		
		// Metadta entry
		struct ME			// 64 Byte, cover 128 MB
		{
			bool valid; 			// Valid bit
			int stride[64];			// Stide (2 bit), 0(not valid), 1(1), 512(2), 262144(3)
			int step[64];			// Step (4 bit)
			// IntPtr vpn_tag;		// VPN Tag (24 bit)
			PTFrame *next_level[64];	// 8 entries
		};

		// Metadata Table Frame
		struct MTFrame			// 512 KB, cover 1 TB
		{
			ME 	*entries;	// 8192 entries 
			IntPtr	emulated_ppn;	// Address of the frame in the physical memory (this is emulated)
		};

		MTFrame *root;		  	// Root of the radix tree
		int m_frame_size; 	  	// TODO[DPT] : Number of the using 2MB pages
		
		std::ofstream log_file; 	// Log file for the page table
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
		PageTableDPT(int core_id, String name, String type, int page_sizes, int *page_size_list, int levels, int frame_size, bool is_guest = false);
		PTWResult initializeWalk(IntPtr address, bool count, bool is_prefetch = false, bool restart_walk = false);
		int updatePageTableFrames(IntPtr address, IntPtr core_id, IntPtr ppn, int page_size, std::vector<UInt64> frames);
		void deletePage(IntPtr address);
		IntPtr getPhysicalSpace(int size);
		String getType() { return "radix"; };
		int getMaxLevel() { return 2; };

		// TODO[DPT] : Hash function
		IntPtr hashFunction(IntPtr address, int table_size);
	};
}

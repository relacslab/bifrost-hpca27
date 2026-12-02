#pragma once
#include "pagetable.h"
#include "pagetable_cuckoo.h"
#include "pagetable_radix.h"
#include "pagetable_hdc.h"
#include "pagetable_ht.h"
#include "pagetable_fpt.h"
#include "pagetable_locality.h"
#include "pagetable_bifrost.h"
#include "dpt.h"
#include "arm_16.h"
#include "arm_64.h"
#include "lvm.h"
#include "sparc.h"
#include "anchor.h"
#include "gtsm.h"
#include "config.hpp"
#include "mimicos.h"

namespace ParametricDramDirectoryMSI
{
	class PageTableFactory
	{
	public:
		static PageTable *createCuckooPageTable(int core_id, String name, String type, int page_sizes, int *page_size_list, int *page_table_sizes, double rehash_threshold, float scale, int ways, bool is_guest)
		{
			return new PageTableCuckoo(core_id, name, type, page_sizes, page_size_list, page_table_sizes, rehash_threshold, scale, ways, is_guest);
		}

		// TODO[ABC_tlb_coalescing] : add option for tlb coalescing
		// TODO[ABC_reordering] : add option for reordering
		// TODO[ABC_block_coalescing] : add option for block coalescing
		// TODO[ABC_ablock_coalescing] : add option for ablock coalescing
		// TODO[ABC] : TLB Increase
		static PageTable *createRadixPageTable(int app_id, String name, String type, int page_sizes, int *page_size_list, int levels, int frame_size, bool is_guest, bool use_hugepage, bool use_coalescing, int coalescing_factor, int tlb_coalescing_factor, bool use_reordering, bool use_bcoalescing, int use_abcoalescing, int ro_bits, bool use_pte_increase, bool use_agile, bool use_coalescing_access, bool use_packing_access)
		{
			std::cout << "[Radix Page Table] Creating 4-level Radix table with name: " << name << "for app id: " << app_id << std::endl;
			std::cout << "[Radix Page Table] Page sizes: " << page_sizes << std::endl;
			for (int i = 0; i < page_sizes; i++)
			{
				std::cout << "[Page Table] Page size: " << page_size_list[i] << std::endl;
			}
			std::cout << "[Radix Page Table] Levels: " << levels << std::endl;
			std::cout << "[Radix Page Table] Frame size: " << frame_size << " entries" << std::endl;
		
			// TODO[ABC_tlb_coalescing] : add option for tlb coalescing
			std::cout << "[Radix Page Table] Use Hugepage: " << use_hugepage << std::endl;
			std::cout << "[Radix Page Table] Use Coalescing: " << use_coalescing << std::endl;
			std::cout << "[Radix Page Table] Coalescing Factor: " << coalescing_factor << std::endl;
			std::cout << "[Radix Page Table] TLB Coalescing Factor: " << tlb_coalescing_factor << std::endl;
			// TODO[ABC_reordering] : add option for reordering
			std::cout << "[Radix Page Table] Use Reordering: " << use_reordering << std::endl;
			// TODO[ABC_block_coalescing] : add option for block coalescing
			std::cout << "[Radix Page Table] Use BCoalescing: " << use_bcoalescing << std::endl;
			// TODO[ABC_ablock_coalescing] : add option for ablock coalescing
			std::cout << "[Radix Page Table] Use ABCoalescing: " << use_abcoalescing << std::endl;
			// TODO[ABC_sm_rg] : add option for split/merge RG
			std::cout << "[Radix Page Table] Use ro_bits: " << ro_bits << std::endl;
			// TODO[ABC] : TLB Increase
			std::cout << "[Radix Page Table] Use PTE increase: " << use_pte_increase << std::endl;
			std::cout << "[Radix Page Table] Use Agile: " << use_agile << std::endl;
			// TODO[ABC_coalescing_access]
			std::cout << "[Radix Page Table] Use coalescing access: " << use_coalescing_access << std::endl;
			std::cout << "[Radix Page Table] Use packing access: " << use_packing_access << std::endl;

			return new PageTableRadix(app_id, name, type, page_sizes, page_size_list, levels, frame_size, is_guest, use_hugepage, use_coalescing, coalescing_factor, tlb_coalescing_factor, use_reordering, use_bcoalescing, use_abcoalescing, ro_bits, use_pte_increase, use_agile, use_coalescing_access, use_packing_access);
		}
		
		// TODO[Bifrost]
		static PageTable *createBifrostPageTable(int app_id, String name, String type, int page_sizes, int *page_size_list, int levels, int frame_size, bool is_guest, int default_aps_bit, bool aps_bit_selection, double free_page_ratio)
		{
			std::cout << "[Bifrost Page Table] Creating 4-level Radix table with name: " << name << " for app id: " << app_id << std::endl;
			std::cout << "[Bifrost Page Table] Page sizes: " << page_sizes << std::endl;
			for (int i = 0; i < page_sizes; i++)
			{
				std::cout << "[Page Table] Page size: " << page_size_list[i] << std::endl;
			}
			std::cout << "[Bifrost Page Table] Default aps bit: " << default_aps_bit << std::endl;
			std::cout << "[Bifrost Page Table] Use aps bit selection: " << aps_bit_selection << std::endl;
			std::cout << "[Bifrost Page Table] Use free page ratio: " << free_page_ratio << std::endl;
			std::cout << "[Bifrost Page Table] Levels: " << levels << std::endl;
			std::cout << "[Biforst Page Table] Frame size: " << frame_size << " entries" << std::endl;
			return new PageTableBifrost(app_id, name, type, page_sizes, page_size_list, levels, frame_size, is_guest, default_aps_bit, aps_bit_selection, free_page_ratio);
		}
		
		// TODO[Gtsm]
		static PageTable *createGtsmPageTable(int app_id, String name, String type, int page_sizes, int *page_size_list, int levels, int frame_size, bool is_guest, double free_page_ratio)
		{
			std::cout << "[Gtsm Page Table] Creating 4-level Radix table with name: " << name << " for app id: " << app_id << std::endl;
			std::cout << "[Gtsm Page Table] Page sizes: " << page_sizes << std::endl;
			for (int i = 0; i < page_sizes; i++)
			{
				std::cout << "[Page Table] Page size: " << page_size_list[i] << std::endl;
			}
			std::cout << "[Gtsm Page Table] Levels: " << levels << std::endl;
			std::cout << "[Gtsm Page Table] Use free page ratio: " << free_page_ratio << std::endl;
			std::cout << "[Gtsm Page Table] Frame size: " << frame_size << " entries" << std::endl;
			return new PageTableGtsm(app_id, name, type, page_sizes, page_size_list, levels, frame_size, is_guest, free_page_ratio);
		}
		
		// TODO[Anchor]
		static PageTable *createAnchorPageTable(int app_id, String name, String type, int page_sizes, int *page_size_list, int levels, int frame_size, bool is_guest, int default_aps_bit, bool aps_bit_selection)
		{
			std::cout << "[Bifrost Page Table] Creating 4-level Radix table with name: " << name << " for app id: " << app_id << std::endl;
			std::cout << "[Bifrost Page Table] Page sizes: " << page_sizes << std::endl;
			for (int i = 0; i < page_sizes; i++)
			{
				std::cout << "[Page Table] Page size: " << page_size_list[i] << std::endl;
			}
			std::cout << "[Bifrost Page Table] Default aps bit: " << default_aps_bit << std::endl;
			std::cout << "[Bifrost Page Table] Use aps bit selection: " << aps_bit_selection << std::endl;
			std::cout << "[Bifrost Page Table] Levels: " << levels << std::endl;
			std::cout << "[Biforst Page Table] Frame size: " << frame_size << " entries" << std::endl;
			return new PageTableAnchor(app_id, name, type, page_sizes, page_size_list, levels, frame_size, is_guest, default_aps_bit, aps_bit_selection);
		}
		
		// TODO[DPT]
		static PageTable *createDPTPageTable(int app_id, String name, String type, int page_sizes, int *page_size_list, int levels, int frame_size, bool is_guest)
		{
			std::cout << "[Bifrost Page Table] Creating 4-level DPT Radix table with name: " << name << " for app id: " << app_id << std::endl;
			std::cout << "[Bifrost Page Table] Page sizes: " << page_sizes << std::endl;
			for (int i = 0; i < page_sizes; i++)
			{
				std::cout << "[Page Table] Page size: " << page_size_list[i] << std::endl;
			}
			std::cout << "[Bifrost Page Table] Levels: " << levels << std::endl;
			std::cout << "[Biforst Page Table] Frame size: " << frame_size << " entries" << std::endl;
			assert((frame_size != 0) && "frame_size must not be zero");
			return new PageTableDPT(app_id, name, type, page_sizes, page_size_list, levels, frame_size, is_guest);
		}

		// TODO[ARM16]
		static PageTable *createARM16PageTable(int app_id, String name, String type, int page_sizes, int *page_size_list, int levels, int frame_size, bool is_guest)
		{
			std::cout << "[Bifrost Page Table] Creating 4-level ARM16 Radix table with name: " << name << " for app id: " << app_id << std::endl;
			std::cout << "[Bifrost Page Table] Page sizes: " << page_sizes << std::endl;
			for (int i = 0; i < page_sizes; i++)
			{
				std::cout << "[Page Table] Page size: " << page_size_list[i] << std::endl;
			}
			std::cout << "[Bifrost Page Table] Levels: " << levels << std::endl;
			std::cout << "[Biforst Page Table] Frame size: " << frame_size << " entries" << std::endl;
			return new PageTableARM16(app_id, name, type, page_sizes, page_size_list, levels, frame_size, is_guest);
		}

		// TODO[ARM64]
		static PageTable *createARM64PageTable(int app_id, String name, String type, int page_sizes, int *page_size_list, int levels, int frame_size, bool is_guest)
		{
			std::cout << "[Bifrost Page Table] Creating 4-level ARM16 Radix table with name: " << name << " for app id: " << app_id << std::endl;
			std::cout << "[Bifrost Page Table] Page sizes: " << page_sizes << std::endl;
			for (int i = 0; i < page_sizes; i++)
			{
				std::cout << "[Page Table] Page size: " << page_size_list[i] << std::endl;
			}
			std::cout << "[Bifrost Page Table] Levels: " << levels << std::endl;
			std::cout << "[Biforst Page Table] Frame size: " << frame_size << " entries" << std::endl;
			return new PageTableARM64(app_id, name, type, page_sizes, page_size_list, levels, frame_size, is_guest);
		}

		// TODO[SPARC]
		static PageTable *createSPARCPageTable(int app_id, String name, String type, int page_sizes, int *page_size_list, int frame_size, bool is_guest)
		{
			std::cout << "[Bifrost Page Table] Creating SPARC hash table with name: " << name << " for app id: " << app_id << std::endl;
			std::cout << "[Bifrost Page Table] Page sizes: " << page_sizes << std::endl;
			for (int i = 0; i < page_sizes; i++)
			{
				std::cout << "[Page Table] Page size: " << page_size_list[i] << std::endl;
			}
			std::cout << "[Biforst Page Table] Frame size: " << frame_size << " entries" << std::endl;
			return new PageTableSPARC(app_id, name, type, page_sizes, page_size_list, frame_size, is_guest);
		}
		
		// TODO[LVM]
		static PageTable *createLVMPageTable(int app_id, String name, String type, int page_sizes, int *page_size_list, int levels, int frame_size, bool is_guest)
		{
			std::cout << "[Bifrost Page Table] Creating 4-level Radix table with name: " << name << " for app id: " << app_id << std::endl;
			std::cout << "[Bifrost Page Table] Page sizes: " << page_sizes << std::endl;
			for (int i = 0; i < page_sizes; i++)
			{
				std::cout << "[Page Table] Page size: " << page_size_list[i] << std::endl;
			}
			std::cout << "[Biforst Page Table] Frame size: " << frame_size << " entries" << std::endl;
			return new PageTableLVM(app_id, name, type, page_sizes, page_size_list, levels, frame_size, is_guest);
		}
		

		static PageTable *createRadixPageTableLocality(int app_id, String name, String type, int page_sizes, int *page_size_list, int levels, int frame_size, bool is_guest, bool use_hugepage, bool use_coalescing, int coalescing_factor, int tlb_coalescing_factor, bool use_reordering, bool use_bcoalescing, int use_abcoalescing, int ro_bits, bool use_pte_increase, bool use_agile, int pte_cacheblock)
		{
			std::cout << "[Radix Page Table] Creating 4-level Radix table with name: " << name << "for app id: " << app_id << std::endl;
			std::cout << "[Radix Page Table] Page sizes: " << page_sizes << std::endl;
			for (int i = 0; i < page_sizes; i++)
			{
				std::cout << "[Page Table] Page size: " << page_size_list[i] << std::endl;
			}
			std::cout << "[Radix Page Table] Levels: " << levels << std::endl;
			std::cout << "[Radix Page Table] Frame size: " << frame_size << " entries" << std::endl;
		
			// TODO[ABC_tlb_coalescing] : add option for tlb coalescing
			std::cout << "[Radix Page Table] Use Hugepage: " << use_hugepage << std::endl;
			std::cout << "[Radix Page Table] Use Coalescing: " << use_coalescing << std::endl;
			std::cout << "[Radix Page Table] Coalescing Factor: " << coalescing_factor << std::endl;
			std::cout << "[Radix Page Table] TLB Coalescing Factor: " << tlb_coalescing_factor << std::endl;
			// TODO[ABC_reordering] : add option for reordering
			std::cout << "[Radix Page Table] Use Reordering: " << use_reordering << std::endl;
			// TODO[ABC_block_coalescing] : add option for block coalescing
			std::cout << "[Radix Page Table] Use BCoalescing: " << use_bcoalescing << std::endl;
			// TODO[ABC_ablock_coalescing] : add option for ablock coalescing
			std::cout << "[Radix Page Table] Use ABCoalescing: " << use_abcoalescing << std::endl;
			// TODO[ABC_sm_rg] : add option for split/merge RG
			std::cout << "[Radix Page Table] Use ro_bits: " << ro_bits << std::endl;
			// TODO[ABC] : TLB Increase
			std::cout << "[Radix Page Table] Use PTE increase: " << use_pte_increase << std::endl;
			std::cout << "[Radix Page Table] Use Agile: " << use_agile << std::endl;
			// TODO[ABC_LOCALITY]
			std::cout << "[Radix Page Table] PTE CACHE BLOCK: " << pte_cacheblock << std::endl;

			return new PageTableRadixLocality(app_id, name, type, page_sizes, page_size_list, levels, frame_size, is_guest, use_hugepage, use_coalescing, coalescing_factor, tlb_coalescing_factor, use_reordering, use_bcoalescing, use_abcoalescing, ro_bits, use_pte_increase, use_agile, pte_cacheblock);
		}

		static PageTable *createFlattenRadixPageTable(int app_id, String name, String type, int page_sizes, int *page_size_list, int levels, int frame_size, bool is_guest, bool use_coalescing, int coalescing_factor)
		{
			std::cout << "[Flatten Page Table] Creating 3-level Radix table with name: " << name << "for app id: " << app_id << std::endl;
			std::cout << "[Flatten Page Table] Page sizes: " << page_sizes << std::endl;
			for (int i = 0; i < page_sizes; i++)
			{
				std::cout << "[Page Table] Page size: " << page_size_list[i] << std::endl;
			}
			std::cout << "[Flatten Page Table] Levels: " << levels << std::endl;
			std::cout << "[Flatten Page Table] Frame size: " << frame_size << " entries" << std::endl;
		
			// TODO[ABC_tlb_coalescing] : add option for tlb coalescing
			std::cout << "[Flatten Page Table] Use Coalescing: " << use_coalescing << std::endl;
			std::cout << "[Flatten Page Table] Coalescing Factor: " << coalescing_factor << std::endl;

			return new FlattenPageTableRadix(app_id, name, type, page_sizes, page_size_list, levels, frame_size, is_guest, use_coalescing, coalescing_factor);
		}

		static PageTable *createHDCPageTable(int core_id, String name, String type, int page_sizes, int *page_size_list, int *page_table_size_list, bool is_guest)
		{
			std::cout << "[HDC Page Table] Creating Hash Dont Cache table  [SIGMETRICS 2016] with name: " << name << std::endl;
			std::cout << "[HDC Page Table] Page sizes: " << page_sizes << std::endl;
			for (int i = 0; i < page_sizes; i++)
			{
				std::cout << "[HDC Page Table] Page size: " << page_size_list[i] << std::endl;
			}
			std::cout << "[HDC Page Table] Page table sizes: " << std::endl;
			for (int i = 0; i < page_sizes; i++)
			{
				std::cout << "[HDC Page Table] Page table size: " << page_table_size_list[i] << std::endl;
			}

			return new PageTableHDC(core_id, name, type, page_sizes, page_size_list, page_table_size_list, is_guest);
		}

		static PageTable *createHTPageTable(int core_id, String name, String type, int page_sizes, int *page_size_list, int *page_table_size_list, bool is_guest)
		{
			return new PageTableHT(core_id, name, type, page_sizes, page_size_list, page_table_size_list, is_guest);
		}

		static PageTable *createPageTable(String type, String name, UInt64 app_id, bool is_guest = false)
		{

			if (type == "elastic_cuckoo")
			{
				int page_sizes = Sim()->getCfg()->getInt("perf_model/" + name + "/page_sizes");

				double rehash_threshold = (double)Sim()->getCfg()->getFloat("perf_model/" + name + "/rehash_threshold");

				int ways = Sim()->getCfg()->getInt("perf_model/" + name + "/ways");

				float scale = Sim()->getCfg()->getFloat("perf_model/" + name + "/scale");

				int *page_size_list = new int[page_sizes];

				for (int i = 0; i < page_sizes; i++)
				{
					page_size_list[i] = Sim()->getCfg()->getIntArray("perf_model/" + name + "/page_size_list", i);
				}

				int *page_table_size_list = new int[page_sizes];

				for (int i = 0; i < page_sizes; i++)
				{
					page_table_size_list[i] = Sim()->getCfg()->getIntArray("perf_model/" + name + "/page_table_size_list", i);
				}
				return createCuckooPageTable(app_id, name, type, page_sizes, page_size_list, page_table_size_list, rehash_threshold, scale, ways, is_guest);
			}

			if (type == "radix")
			{
				String mimicos_name;
				if (is_guest == true)
					mimicos_name = Sim()->getMimicOS_VM()->getName();
				else
					mimicos_name = Sim()->getMimicOS()->getName();

				// Core* core = Sim()->getCoreManager()->getCoreFromID(app_id);

				int page_sizes = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/page_sizes");
				int *page_size_list = new int[page_sizes];

				for (int i = 0; i < page_sizes; i++)
				{
					page_size_list[i] = Sim()->getCfg()->getIntArray("perf_model/" + mimicos_name + "/" + name + "/page_size_list", i);
				}

				int levels = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/levels");
				int frame_size = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/frame_size");

				// TODO[ABC_tlb_coalescing] : includ the page size of tlb_coalescing
				bool use_hugepage = true;
				if (Sim()->getCfg()->hasKey("perf_model/" + mimicos_name + "/" + name + "/use_hugepage")) {
					use_hugepage = Sim()->getCfg()->getBool("perf_model/" + mimicos_name + "/" + name + "/use_hugepage");
				}
				bool use_coalescing = false;
				if (Sim()->getCfg()->hasKey("perf_model/" + mimicos_name + "/" + name + "/use_coalescing")) {
					use_coalescing = Sim()->getCfg()->getBool("perf_model/" + mimicos_name + "/" + name + "/use_coalescing");
				}
				int coalescing_factor = 8;
				if (Sim()->getCfg()->hasKey("perf_model/" + mimicos_name + "/" + name + "/coalescing_factor")) {
					coalescing_factor = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/coalescing_factor");
				}
				int tlb_coalescing_factor = coalescing_factor;
				if (Sim()->getCfg()->hasKey("perf_model/" + mimicos_name + "/" + name + "/tlb_coalescing_factor")) {
					tlb_coalescing_factor = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/tlb_coalescing_factor");
				}
				// TODO[ABC_reordering] : add option for reordering
				bool use_reordering = false;
				if (Sim()->getCfg()->hasKey("perf_model/" + mimicos_name + "/" + name + "/use_reordering")) {
					use_reordering = Sim()->getCfg()->getBool("perf_model/" + mimicos_name + "/" + name + "/use_reordering");
				}
				// TODO[ABC_block_coalescing] : add option for block_coalescing
				bool use_bcoalescing = false;
				if (Sim()->getCfg()->hasKey("perf_model/" + mimicos_name + "/" + name + "/use_bcoalescing")) {
					use_bcoalescing = Sim()->getCfg()->getBool("perf_model/" + mimicos_name + "/" + name + "/use_bcoalescing");
				}
				// TODO[ABC_ablock_coalescing] : add option for ablock_coalescing
				/*
				bool use_abcoalescing = false;
				if (Sim()->getCfg()->hasKey("perf_model/" + mimicos_name + "/" + name + "/use_abcoalescing")) {
					use_abcoalescing = Sim()->getCfg()->getBool("perf_model/" + mimicos_name + "/" + name + "/use_abcoalescing");
				}
				*/
				int use_abcoalescing = 0;
				if (Sim()->getCfg()->hasKey("perf_model/" + mimicos_name + "/" + name + "/use_abcoalescing")) {
					use_abcoalescing = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/use_abcoalescing");
				}
				// TODO[ABC_sm_rg] : add option for block_coalescing
				int ro_bits = 8;
				if (Sim()->getCfg()->hasKey("perf_model/" + mimicos_name + "/" + name + "/ro_bits")) {
					ro_bits = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/ro_bits");
				}
				// TODO[ABC] : TLB Increase
				bool use_pte_increase = false;
				if (Sim()->getCfg()->hasKey("perf_model/" + mimicos_name + "/" + name + "/use_pte_increase")) {
					use_pte_increase = Sim()->getCfg()->getBool("perf_model/" + mimicos_name + "/" + name + "/use_pte_increase");
				}
				// TODO[ABC] : TLB Increase
				bool use_agile = false;
				if (Sim()->getCfg()->hasKey("perf_model/" + mimicos_name + "/" + name + "/use_agile")) {
					use_agile = Sim()->getCfg()->getBool("perf_model/" + mimicos_name + "/" + name + "/use_agile");
				}
				// TODO[ABC_coalescing_access]
				bool use_coalescing_access = false;
				if (Sim()->getCfg()->hasKey("perf_model/" + mimicos_name + "/" + name + "/use_coalescing_access")) {
					use_coalescing_access = Sim()->getCfg()->getBool("perf_model/" + mimicos_name + "/" + name + "/use_coalescing_access");
				}
				bool use_packing_access = false;
				if (Sim()->getCfg()->hasKey("perf_model/" + mimicos_name + "/" + name + "/use_packing_access")) {
					use_packing_access = Sim()->getCfg()->getBool("perf_model/" + mimicos_name + "/" + name + "/use_packing_access");
				}
				
				// TODO[ABC_tlb_coalescing] : includ the page size of tlb_coalescing
				// TODO[ABC_reordering] : add option for reordering
				// TODO[ABC_block_coalescing] : add option for block_coalescing
				// TODO[ABC_ablock_coalescing] : add option for ablock_coalescing
				// TODO[ABC] : TLB Increase
				// return createRadixPageTable(app_id, name, type, page_sizes, page_size_list, levels, frame_size, is_guest, use_hugepage, use_coalescing, coalescing_factor, tlb_coalescing_factor, use_reordering, use_bcoalescing, use_abcoalescing, ro_bits, use_pte_increase);
				return createRadixPageTable(app_id, name, type, page_sizes, page_size_list, levels, frame_size, is_guest, use_hugepage, use_coalescing, coalescing_factor, tlb_coalescing_factor, use_reordering, use_bcoalescing, use_abcoalescing, ro_bits, use_pte_increase, use_agile, use_coalescing_access, use_packing_access);
			}
			else if (type == "bifrost") //TODO[Bifrost]
			{
				String mimicos_name;
				if (is_guest == true)
					mimicos_name = Sim()->getMimicOS_VM()->getName();
				else
					mimicos_name = Sim()->getMimicOS()->getName();

				std::cout << "[Bifrost] Start to make Bifrost Page table size: " << std::endl;
				// Core* core = Sim()->getCoreManager()->getCoreFromID(app_id);

				int page_sizes = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/page_sizes");
				int *page_size_list = new int[page_sizes];

				for (int i = 0; i < page_sizes; i++)
				{
					page_size_list[i] = Sim()->getCfg()->getIntArray("perf_model/" + mimicos_name + "/" + name + "/page_size_list", i);
				}

				int levels = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/levels");
				int frame_size = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/frame_size");

				int default_aps = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/default_aps");
				bool selection_aps = Sim()->getCfg()->getBool("perf_model/" + mimicos_name + "/" + name + "/selection_aps");
				double free_page_ratio = (double)Sim()->getCfg()->getFloat("perf_model/" + mimicos_name + "/" + name + "/free_page_ratio");

				// return createBifrostPageTable(app_id, name, type, page_sizes, page_size_list, levels, frame_size, is_guest);
				return createBifrostPageTable(app_id, name, type, page_sizes, page_size_list, levels, frame_size, is_guest, default_aps, selection_aps, free_page_ratio);
			}
			else if (type == "gtsm") //TODO[GTSM]
			{
				String mimicos_name;
				if (is_guest == true)
					mimicos_name = Sim()->getMimicOS_VM()->getName();
				else
					mimicos_name = Sim()->getMimicOS()->getName();

				std::cout << "[Gtsm] Start to make Bifrost Page table size: " << std::endl;
				// Core* core = Sim()->getCoreManager()->getCoreFromID(app_id);

				int page_sizes = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/page_sizes");
				int *page_size_list = new int[page_sizes];

				for (int i = 0; i < page_sizes; i++)
				{
					page_size_list[i] = Sim()->getCfg()->getIntArray("perf_model/" + mimicos_name + "/" + name + "/page_size_list", i);
				}

				int levels = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/levels");
				int frame_size = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/frame_size");

				double free_page_ratio = (double)Sim()->getCfg()->getFloat("perf_model/" + mimicos_name + "/" + name + "/free_page_ratio");

				return createGtsmPageTable(app_id, name, type, page_sizes, page_size_list, levels, frame_size, is_guest, free_page_ratio);
			}
			else if (type == "anchor") //TODO[Anchor]
			{
				String mimicos_name;
				if (is_guest == true)
					mimicos_name = Sim()->getMimicOS_VM()->getName();
				else
					mimicos_name = Sim()->getMimicOS()->getName();

				// Core* core = Sim()->getCoreManager()->getCoreFromID(app_id);

				int page_sizes = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/page_sizes");
				int *page_size_list = new int[page_sizes];

				for (int i = 0; i < page_sizes; i++)
				{
					page_size_list[i] = Sim()->getCfg()->getIntArray("perf_model/" + mimicos_name + "/" + name + "/page_size_list", i);
				}

				int levels = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/levels");
				int frame_size = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/frame_size");

				int default_aps = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/default_aps");
				bool selection_aps = Sim()->getCfg()->getBool("perf_model/" + mimicos_name + "/" + name + "/selection_aps");

				// return createBifrostPageTable(app_id, name, type, page_sizes, page_size_list, levels, frame_size, is_guest);
				return createAnchorPageTable(app_id, name, type, page_sizes, page_size_list, levels, frame_size, is_guest, default_aps, selection_aps);
			}
			else if (type == "dpt") //TODO[DPT]
			{
				String mimicos_name;
				if (is_guest == true)
					mimicos_name = Sim()->getMimicOS_VM()->getName();
				else
					mimicos_name = Sim()->getMimicOS()->getName();

				int page_sizes = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/page_sizes");
				int *page_size_list = new int[page_sizes];

				for (int i = 0; i < page_sizes; i++)
				{
					page_size_list[i] = Sim()->getCfg()->getIntArray("perf_model/" + mimicos_name + "/" + name + "/page_size_list", i);
				}

				int levels = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/levels");		// 4
				int frame_size = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/frame_size");	// TODO[DPT] : Free huge page

				return createDPTPageTable(app_id, name, type, page_sizes, page_size_list, levels, frame_size, is_guest);
			}
			else if (type == "arm_16") //TODO[ARM_16]
			{
				String mimicos_name;
				if (is_guest == true)
					mimicos_name = Sim()->getMimicOS_VM()->getName();
				else
					mimicos_name = Sim()->getMimicOS()->getName();

				// Core* core = Sim()->getCoreManager()->getCoreFromID(app_id);

				int page_sizes = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/page_sizes");
				int *page_size_list = new int[page_sizes];

				for (int i = 0; i < page_sizes; i++)
				{
					page_size_list[i] = Sim()->getCfg()->getIntArray("perf_model/" + mimicos_name + "/" + name + "/page_size_list", i);
				}

				int levels = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/levels");		// 4
				int frame_size = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/frame_size");	// 2048

				return createARM16PageTable(app_id, name, type, page_sizes, page_size_list, levels, frame_size, is_guest);
			}
			else if (type == "arm_64") //TODO[ARM_64]
			{
				String mimicos_name;
				if (is_guest == true)
					mimicos_name = Sim()->getMimicOS_VM()->getName();
				else
					mimicos_name = Sim()->getMimicOS()->getName();

				// Core* core = Sim()->getCoreManager()->getCoreFromID(app_id);

				int page_sizes = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/page_sizes");
				int *page_size_list = new int[page_sizes];

				for (int i = 0; i < page_sizes; i++)
				{
					page_size_list[i] = Sim()->getCfg()->getIntArray("perf_model/" + mimicos_name + "/" + name + "/page_size_list", i);
				}

				int levels = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/levels");		// 4
				int frame_size = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/frame_size");	// 2048

				return createARM64PageTable(app_id, name, type, page_sizes, page_size_list, levels, frame_size, is_guest);
			}
			else if (type == "sparc")
			{
				String mimicos_name;
				if (is_guest == true)
					mimicos_name = Sim()->getMimicOS_VM()->getName();
				else
					mimicos_name = Sim()->getMimicOS()->getName();

				// Core* core = Sim()->getCoreManager()->getCoreFromID(app_id);

				int page_sizes = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/page_sizes");
				int *page_size_list = new int[page_sizes];

				for (int i = 0; i < page_sizes; i++)
				{
					page_size_list[i] = Sim()->getCfg()->getIntArray("perf_model/" + mimicos_name + "/" + name + "/page_size_list", i);
				}

				int frame_size = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/frame_size");	// 2048

				return createSPARCPageTable(app_id, name, type, page_sizes, page_size_list, frame_size, is_guest);
			}
			else if (type == "lvm")
			{
				String mimicos_name;
				if (is_guest == true)
					mimicos_name = Sim()->getMimicOS_VM()->getName();
				else
					mimicos_name = Sim()->getMimicOS()->getName();

				// Core* core = Sim()->getCoreManager()->getCoreFromID(app_id);

				int page_sizes = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/page_sizes");
				int *page_size_list = new int[page_sizes];

				for (int i = 0; i < page_sizes; i++)
				{
					page_size_list[i] = Sim()->getCfg()->getIntArray("perf_model/" + mimicos_name + "/" + name + "/page_size_list", i);
				}

				int levels = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/levels");
				int frame_size = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/frame_size");	// 2048

				return createLVMPageTable(app_id, name, type, page_sizes, page_size_list, levels, frame_size, is_guest);
			}
			else if (type == "radix_locality")
			{
				String mimicos_name;
				if (is_guest == true)
					mimicos_name = Sim()->getMimicOS_VM()->getName();
				else
					mimicos_name = Sim()->getMimicOS()->getName();

				// Core* core = Sim()->getCoreManager()->getCoreFromID(app_id);

				int page_sizes = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/page_sizes");
				int *page_size_list = new int[page_sizes];

				for (int i = 0; i < page_sizes; i++)
				{
					page_size_list[i] = Sim()->getCfg()->getIntArray("perf_model/" + mimicos_name + "/" + name + "/page_size_list", i);
				}

				int levels = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/levels");
				int frame_size = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/frame_size");

				// TODO[ABC_tlb_coalescing] : includ the page size of tlb_coalescing
				bool use_hugepage = true;
				if (Sim()->getCfg()->hasKey("perf_model/" + mimicos_name + "/" + name + "/use_hugepage")) {
					use_hugepage = Sim()->getCfg()->getBool("perf_model/" + mimicos_name + "/" + name + "/use_hugepage");
				}
				bool use_coalescing = false;
				if (Sim()->getCfg()->hasKey("perf_model/" + mimicos_name + "/" + name + "/use_coalescing")) {
					use_coalescing = Sim()->getCfg()->getBool("perf_model/" + mimicos_name + "/" + name + "/use_coalescing");
				}
				int coalescing_factor = 8;
				if (Sim()->getCfg()->hasKey("perf_model/" + mimicos_name + "/" + name + "/coalescing_factor")) {
					coalescing_factor = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/coalescing_factor");
				}
				int tlb_coalescing_factor = coalescing_factor;
				if (Sim()->getCfg()->hasKey("perf_model/" + mimicos_name + "/" + name + "/tlb_coalescing_factor")) {
					tlb_coalescing_factor = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/tlb_coalescing_factor");
				}
				// TODO[ABC_reordering] : add option for reordering
				bool use_reordering = false;
				if (Sim()->getCfg()->hasKey("perf_model/" + mimicos_name + "/" + name + "/use_reordering")) {
					use_reordering = Sim()->getCfg()->getBool("perf_model/" + mimicos_name + "/" + name + "/use_reordering");
				}
				// TODO[ABC_block_coalescing] : add option for block_coalescing
				bool use_bcoalescing = false;
				if (Sim()->getCfg()->hasKey("perf_model/" + mimicos_name + "/" + name + "/use_bcoalescing")) {
					use_bcoalescing = Sim()->getCfg()->getBool("perf_model/" + mimicos_name + "/" + name + "/use_bcoalescing");
				}
				// TODO[ABC_ablock_coalescing] : add option for ablock_coalescing
				/*
				bool use_abcoalescing = false;
				if (Sim()->getCfg()->hasKey("perf_model/" + mimicos_name + "/" + name + "/use_abcoalescing")) {
					use_abcoalescing = Sim()->getCfg()->getBool("perf_model/" + mimicos_name + "/" + name + "/use_abcoalescing");
				}
				*/
				int use_abcoalescing = 0;
				if (Sim()->getCfg()->hasKey("perf_model/" + mimicos_name + "/" + name + "/use_abcoalescing")) {
					use_abcoalescing = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/use_abcoalescing");
				}
				// TODO[ABC_sm_rg] : add option for block_coalescing
				int ro_bits = 8;
				if (Sim()->getCfg()->hasKey("perf_model/" + mimicos_name + "/" + name + "/ro_bits")) {
					ro_bits = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/ro_bits");
				}
				// TODO[ABC] : TLB Increase
				bool use_pte_increase = false;
				if (Sim()->getCfg()->hasKey("perf_model/" + mimicos_name + "/" + name + "/use_pte_increase")) {
					use_pte_increase = Sim()->getCfg()->getBool("perf_model/" + mimicos_name + "/" + name + "/use_pte_increase");
				}
				// TODO[ABC] : TLB Increase
				bool use_agile = false;
				if (Sim()->getCfg()->hasKey("perf_model/" + mimicos_name + "/" + name + "/use_agile")) {
					use_agile = Sim()->getCfg()->getBool("perf_model/" + mimicos_name + "/" + name + "/use_agile");
				}
				
				// TODO[ABC_LOCALITY]
				int pte_cacheblock = 8;
				if (Sim()->getCfg()->hasKey("perf_model/" + mimicos_name + "/" + name + "/pte_cacheblock")) {
					pte_cacheblock = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/pte_cacheblock");
				}
				
				// TODO[ABC_tlb_coalescing] : includ the page size of tlb_coalescing
				// TODO[ABC_reordering] : add option for reordering
				// TODO[ABC_block_coalescing] : add option for block_coalescing
				// TODO[ABC_ablock_coalescing] : add option for ablock_coalescing
				// TODO[ABC] : TLB Increase
				// TODO[ABC_LOCALITY]
				return createRadixPageTableLocality(app_id, name, type, page_sizes, page_size_list, levels, frame_size, is_guest, use_hugepage, use_coalescing, coalescing_factor, tlb_coalescing_factor, use_reordering, use_bcoalescing, use_abcoalescing, ro_bits, use_pte_increase, use_agile, pte_cacheblock);
			}
			// TODO[ABC_FPT] : Create FPT
			else if (type == "flatten_page_table")
			{
				String mimicos_name;
				if (is_guest == true)
					mimicos_name = Sim()->getMimicOS_VM()->getName();
				else
					mimicos_name = Sim()->getMimicOS()->getName();

				// Core* core = Sim()->getCoreManager()->getCoreFromID(app_id);

				int page_sizes = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/page_sizes");
				int *page_size_list = new int[page_sizes];

				for (int i = 0; i < page_sizes; i++)
				{
					page_size_list[i] = Sim()->getCfg()->getIntArray("perf_model/" + mimicos_name + "/" + name + "/page_size_list", i);
				}

				int levels = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/levels");
				int frame_size = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/frame_size");

				// TODO[ABC_tlb_coalescing] : includ the page size of tlb_coalescing
				bool use_coalescing = false;
				if (Sim()->getCfg()->hasKey("perf_model/" + mimicos_name + "/" + name + "/use_coalescing")) {
					use_coalescing = Sim()->getCfg()->getBool("perf_model/" + mimicos_name + "/" + name + "/use_coalescing");
				}
				int coalescing_factor = 8;
				if (Sim()->getCfg()->hasKey("perf_model/" + mimicos_name + "/" + name + "/coalescing_factor")) {
					coalescing_factor = Sim()->getCfg()->getInt("perf_model/" + mimicos_name + "/" + name + "/coalescing_factor");
				}
				return createFlattenRadixPageTable(app_id, name, type, page_sizes, page_size_list, levels, frame_size, is_guest, use_coalescing, coalescing_factor);
			}
			else if (type == "hash_dont_cache")
			{

				int page_sizes = Sim()->getCfg()->getInt("perf_model/" + name + "/page_sizes");
				int *page_size_list = new int[page_sizes];

				for (int i = 0; i < page_sizes; i++)
				{
					page_size_list[i] = Sim()->getCfg()->getIntArray("perf_model/" + name + "/page_size_list", i);
				}

				int *page_table_size_list = new int[page_sizes];

				for (int i = 0; i < page_sizes; i++)
				{
					page_table_size_list[i] = Sim()->getCfg()->getIntArray("perf_model/" + name + "/page_table_size_list", i);
				}

				return createHDCPageTable(app_id, name, type, page_sizes, page_size_list, page_table_size_list, is_guest);
			}
			else if (type == "hash_table")
			{

				int page_sizes = Sim()->getCfg()->getInt("perf_model/" + name + "/page_sizes");
				int *page_size_list = new int[page_sizes];

				for (int i = 0; i < page_sizes; i++)
				{
					page_size_list[i] = Sim()->getCfg()->getIntArray("perf_model/" + name + "/page_size_list", i);
				}

				int *page_table_size_list = new int[page_sizes];

				for (int i = 0; i < page_sizes; i++)
				{
					page_table_size_list[i] = Sim()->getCfg()->getIntArray("perf_model/" + name + "/page_table_size_list", i);
				}

				return createHTPageTable(app_id, name, type, page_sizes, page_size_list, page_table_size_list, is_guest);
			}
			else
				assert(0 && "Invalid page table name");
		}
	};
}

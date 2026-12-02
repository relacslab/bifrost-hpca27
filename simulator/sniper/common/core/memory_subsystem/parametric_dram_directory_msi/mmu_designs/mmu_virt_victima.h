
#pragma once
#include "../memory_manager.h"
#include "cache_cntlr.h"
#include "subsecond_time.h"
#include "fixed_types.h"
#include "core.h"
#include "shmem_perf_model.h"
#include "pagetable.h"
#include "tlb_subsystem.h"
#include "mmu.h"

namespace ParametricDramDirectoryMSI
{
	class MemoryManagementUnitVirtVictima : public MemoryManagementUnitBase
	{

	private:
		MemoryManager *memory_manager;
		MemoryManagementUnitBase *host_mmu;
		TLBHierarchy *tlb_subsystem;
		MSHR *pt_walkers; 

		//For the log
		std::ofstream log_file;
		std::string log_file_name;

		struct
		{
			UInt64 num_translations;
			UInt64 num_page_table_walks;
			SubsecondTime total_translation_latency;
			SubsecondTime total_walk_latency;
			SubsecondTime total_tlb_latency;
			SubsecondTime *tlb_latency_per_level;
			// TODO[ABC_VIRT]
			SubsecondTime total_guest_walk_latency;
			SubsecondTime total_host_walk_latency;
			// TODO[ABC_VIRT_VICTIMA]
			UInt64 host_victima_lookups;		// Nested TLB block (gPA -> hPA) lookups for the final gPA of a guest PTW
			UInt64 host_victima_hits;
			UInt64 num_host_page_table_walks;	// Host PTWs for the final gPA of a guest PTW

		} translation_stats;
		
	public:
		MemoryManagementUnitVirtVictima(Core *core, MemoryManager *memory_manager, ShmemPerfModel *shmem_perf_model, String name, MemoryManagementUnitBase *nested_mmu);
		~MemoryManagementUnitVirtVictima();
		void instantiatePageTableWalker();
		void instantiateTLBSubsystem();
		void registerMMUStats();
		void discoverVMAs();
		PTWResult filterPTWResult(PTWResult ptw_result, PageTable *page_table, bool count);

		// TODO[ABC_VICTIMA]
		SubsecondTime accessCache(translationPacket packet, SubsecondTime t_start = SubsecondTime::Zero(),
				bool is_prefetch = false, bool is_victima = false) override;

		IntPtr performAddressTranslation(IntPtr eip, IntPtr address, bool instruction, Core::lock_signal_t lock, bool modeled, bool count);
		PageTable* getPageTable();
	
	};
}

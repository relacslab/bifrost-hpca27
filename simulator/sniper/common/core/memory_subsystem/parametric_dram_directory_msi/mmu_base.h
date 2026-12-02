#pragma once
#include "cache_cntlr.h"
#include "subsecond_time.h"
#include "fixed_types.h"
#include "core.h"
#include "shmem_perf_model.h"
#include "pagetable.h"
#include "cache_block_info.h"
#include "stats.h"


namespace ParametricDramDirectoryMSI
{

	class TLBHierarchy;

	class MemoryManagementUnitBase
	{
	protected:

		Core *core;
		MemoryManager *memory_manager;
		ShmemPerfModel *shmem_perf_model;
		String name; 
		MemoryManagementUnitBase* nested_mmu;
		accessedAddresses accesses_for_nest;
		bool is_guest;

		int dram_accesses_during_last_walk;

		// TODO[ABC_VIRT_VICTIMA] : Tag OR-ed into the keys of nested TLB blocks (gPA -> hPA) to separate them from TLB blocks (VA)
		// Set only for the host MMU of virt_victima; 0 for every other MMU
		IntPtr victima_key_tag = 0;

		std::ofstream log_file_mmu;
		std::string log_file_name_mmu;


		struct translationPacket
		{
			IntPtr address;
			IntPtr eip;
			bool instruction;
			Core::lock_signal_t lock_signal;
			CacheBlockInfo::block_type_t type;
			bool modeled;
			bool count;
			translationPacket(IntPtr _address, IntPtr _eip, bool _instruction, Core::lock_signal_t _lock_signal, bool _modeled, bool _count, CacheBlockInfo::block_type_t _type) : address(_address),
																																												   eip(_eip),
																																												   instruction(_instruction),
																																												   lock_signal(_lock_signal),
																																												   type(_type),
																																												   modeled(_modeled),
																																												   count(_count)
			{
			}
			translationPacket()
			{
			}
		};

		// TODO[ABC] : calculate ptw latency per level
		struct 
		{
			SubsecondTime table1_walk_latency;
			SubsecondTime table2_walk_latency;
			SubsecondTime table3_walk_latency;
			SubsecondTime table4_walk_latency;
		} ptw_stats;

	public:
		MemoryManagementUnitBase(Core *_core, MemoryManager *_memory_manager, ShmemPerfModel *_shmem_perf_model, String _name, MemoryManagementUnitBase* _nested_mmu);
		
		void instantiatePageTableWalker();
		void instantiateTLBSubsystem();
		// TODO[ABC] : calculate ptw latency per level
		void registerMMUBaseStats();
		virtual void registerMMUStats() = 0;
		accessedAddresses getAccessesForNest(){

			return accesses_for_nest;
		}

		void clearAccessesForNest(){
			accesses_for_nest.clear();
		}

		virtual IntPtr performAddressTranslation(IntPtr eip, IntPtr address, bool instruction, Core::lock_signal_t lock, bool modeled, bool count) = 0; //Returns translation latency + translated address (physical address)
		virtual IntPtr performAddressTranslationFrontend(IntPtr eip, IntPtr address, bool instruction, Core::lock_signal_t lock, bool modeled, bool count){ return IntPtr(0); };
		virtual IntPtr performAddressTranslationBackend(IntPtr eip, IntPtr address, bool instruction, Core::lock_signal_t lock, bool modeled, bool count){ return IntPtr(0); };
		// TODO[ABC_VICTIMA] : For Insert
		// virtual SubsecondTime accessCache(translationPacket packet, SubsecondTime t_start = SubsecondTime::Zero(),bool is_prefetch = false);
		virtual SubsecondTime accessCache(translationPacket packet, SubsecondTime t_start = SubsecondTime::Zero(),
				bool is_prefetch = false, bool victima_insert = false);
		virtual PTWResult filterPTWResult(PTWResult ptw_result, PageTable *page_table, bool count) = 0;
		virtual void discoverVMAs() = 0;
		// Flush all entries of one PWC level (no-op for MMUs without a PWC)
		virtual void flushPWC(int level) {}

		int getDramAccessesDuringLastWalk() { return dram_accesses_during_last_walk; }
		// TODO[ABC_VICTIMA] : For Insert
		// tuple<SubsecondTime, bool, IntPtr, int> performPTW(IntPtr address, bool modeled, bool count, bool is_prefetch, IntPtr eip, Core::lock_signal_t lock, PageTable *page_table, bool restart_walk);
		tuple<SubsecondTime, bool, IntPtr, int> performPTW(IntPtr address, bool modeled, bool count, bool is_prefetch, IntPtr eip, Core::lock_signal_t lock, 
				PageTable *page_table, bool restart_walk, bool is_victima = false, bool is_asap = false);
		// TODO[ABC_agile_tlb] : add option for tlb prefetcher 
		// SubsecondTime calculatePTWCycles(PTWResult ptw_result, bool count, bool modeled, IntPtr eip, Core::lock_signal_t lock);
		// TODO[ABC_VICTIMA] : For Insertccess
		// SubsecondTime calculatePTWCycles(PTWResult ptw_result, bool count, bool modeled, IntPtr eip, Core::lock_signal_t lock, bool is_prefetch = false);
		SubsecondTime calculatePTWCycles(PTWResult ptw_result, bool count, bool modeled, IntPtr eip, Core::lock_signal_t lock, 
				bool is_prefetch = false, IntPtr virtual_address = 0);
		

		// TODO[ABC_VICTIMA] : For Search
		virtual tuple<SubsecondTime, bool> accessCacheVictima(translationPacket packet, SubsecondTime t_start = SubsecondTime::Zero(),bool is_prefetch = false);
		virtual tuple<SubsecondTime, bool, IntPtr, int> performVICTIMA(IntPtr address, bool modeled, bool count, bool is_prefetch, IntPtr eip, Core::lock_signal_t lock, 
				PageTable *page_table, bool restart_walk);
		virtual tuple<SubsecondTime, bool> calculateVICTIMACycles(IntPtr address, bool count, bool modeled, IntPtr eip, Core::lock_signal_t lock, 
				bool is_prefetch = false);

		// TODO[ABC_VIRT_VICTIMA]
		static const IntPtr VICTIMA_NESTED_KEY_TAG = (IntPtr)1 << 40;
		void setNestedVictima() { victima_key_tag = VICTIMA_NESTED_KEY_TAG; }
		bool isNestedVictima() const { return victima_key_tag != 0; }

		Core* getCore() { return core; }
		String getName() { return name; }
	};
}

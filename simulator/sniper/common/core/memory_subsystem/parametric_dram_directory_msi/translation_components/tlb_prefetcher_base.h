
#pragma once
#include "subsecond_time.h"
#include "fixed_types.h"
#include "core.h"
#include "../memory_manager.h"
#include "shmem_perf_model.h"
#include "pagetable.h"
#include "cache_block_info.h"
#include "trans_defs.h"

namespace ParametricDramDirectoryMSI
{


	class TLBPrefetcherBase
	{

	protected:
		// TODO[ABC_agile_tlb]
		bool use_free; 
	public:
		Core *core;
		ParametricDramDirectoryMSI::MemoryManager *memory_manager;

		ShmemPerfModel *shmem_perf_model;
		TLBPrefetcherBase(Core *_core, MemoryManager *_memory_manager, ShmemPerfModel *_shmem_perf_model, bool _use_free = false) : core(_core), memory_manager(_memory_manager), shmem_perf_model(_shmem_perf_model), use_free(_use_free)
		{
			std::cout << "prefetcher created with use_free " << use_free << std::endl;  
		}
		virtual query_entry PTWTransparent(IntPtr address, IntPtr eip, Core::lock_signal_t lock, bool modeled, bool count, PageTable *pt);
		// TODO[ABC_agile_tlb]
		bool getFree() { return use_free; };
		
		virtual std::vector<query_entry> performPrefetch(IntPtr address, IntPtr eip, Core::lock_signal_t lock, bool modeled, bool count, PageTable *pt) = 0;
		
		// TODO[ABC_agile_tlb]
		virtual std::vector<query_entry> performFreePrefetch(IntPtr address, IntPtr eip, Core::lock_signal_t lock, bool modeled, bool count, PageTable *pt);

	};
}

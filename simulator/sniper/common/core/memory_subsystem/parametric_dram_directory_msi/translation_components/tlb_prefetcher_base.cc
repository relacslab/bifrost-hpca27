
#include "tlb_prefetcher_base.h"
#include "mmu_base.h"
#include "../memory_manager.h"
#include "thread.h"
#include "mimicos.h"
#include "pagetable.h"     
#include <unordered_set> 

namespace ParametricDramDirectoryMSI
{
	// TODO[ABC_agile_tlb]
	query_entry TLBPrefetcherBase::PTWTransparent(IntPtr address, IntPtr eip, Core::lock_signal_t lock, bool modeled, bool count, PageTable *pt)
	{
		SubsecondTime total_walk_latency = SubsecondTime::Zero();
		SubsecondTime total_fault_latency = SubsecondTime::Zero();

		ParametricDramDirectoryMSI::MemoryManager *memory_manager = (ParametricDramDirectoryMSI::MemoryManager *)(Sim()->getCoreManager()->getCoreFromID(core->getId())->getMemoryManager());

		ParametricDramDirectoryMSI::MemoryManagementUnitBase *mmu_base = (ParametricDramDirectoryMSI::MemoryManagementUnitBase *)(memory_manager->getMMU());

		// auto ptw_result = mmu_base->performPTW(address, modeled, count, false, eip, lock);
		auto ptw_result = mmu_base->performPTW(address, modeled, count, true, eip, lock, pt, false);
		total_walk_latency = get<0>(ptw_result);

		if (get<0>(ptw_result) > SubsecondTime::Zero())
		{
			total_fault_latency = get<0>(ptw_result);
		}

		IntPtr ppn_result = get<2>(ptw_result);
		int page_size = get<3>(ptw_result);

		if (ppn_result == 0)
		{ // Initialize walk faileu
			query_entry q;
		 	q.ppn = 0;
			return q;
		}

		query_entry q;
		q.timestamp = shmem_perf_model->getElapsedTime(ShmemPerfModel::_USER_THREAD) + total_walk_latency + total_fault_latency;
		q.address = address;
		q.ppn = ppn_result;
		q.page_size = page_size;
		q.free_distance = 0;
		return q;
	}

	// TODO[ABC_agile_tlb]
	std::vector<query_entry> TLBPrefetcherBase::performFreePrefetch(IntPtr address, IntPtr eip, Core::lock_signal_t lock, bool modeled, bool count, PageTable *pt) 
	{
		auto prefetch_results = performPrefetch(address, eip, lock, modeled, count, pt);
		
		if (!getFree()) {
			return prefetch_results;
		}
		else {
			std::vector<query_entry> results;
			std::unordered_set<IntPtr> seen_ppns;
			for (UInt32 k = 0; k < prefetch_results.size(); k++) {
				auto prefetch_result = prefetch_results[k];
				results.push_back(prefetch_result);
				seen_ppns.insert(prefetch_result.ppn);
			}

			for (UInt32 k = 0; k < prefetch_results.size(); k++) {
				auto prefetch_result = prefetch_results[k];
				auto free_ptw_result = pt->initializeFreeWalk(prefetch_result.address, false, true, false);
				for (const auto& entry : free_ptw_result) {
					IntPtr ppn = std::get<2>(entry);
					if (seen_ppns.find(ppn) == seen_ppns.end()) {
						query_entry q;
						q.timestamp = prefetch_result.timestamp;
						q.address = std::get<1>(entry);
						q.ppn = std::get<2>(entry);
						q.page_size = std::get<0>(entry);
						q.free_distance = std::get<3>(entry);
						results.push_back(q);
						seen_ppns.insert(ppn);
					}
				}
			}
			return results;
		}
	}
}

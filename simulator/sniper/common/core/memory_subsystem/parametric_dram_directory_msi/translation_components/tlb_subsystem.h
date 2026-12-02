#pragma once
#ifndef TLB_SUBSYSTEM_H
#define TLB_SUBSYSTEM_H

#include "tlb.h"
#include "tlb_prefetcher_base.h"
#include "pagesize_predictor_base.h"

namespace ParametricDramDirectoryMSI
{

	typedef std::vector<std::vector<TLB *>> TLBSubsystem;

	class TLBHierarchy
	{

	private:
		std::vector<std::vector<TLB *>> tlbLevels;
		std::vector<std::vector<TLB *>> data_path;
		std::vector<std::vector<TLB *>> instruction_path;
		PageSizePredictorBase *page_size_predictor;
		int numLevels;
		// int *page_size_list;
		int page_sizes;
		int numTLBsPerLevel;

		std::vector<std::vector<ComponentLatency>> tlb_latencies;

		// TODO[ABC_agilt_tlb]
		bool use_free;
		bool use_sampler;
		unsigned int FDT[14];
		unsigned int max_fdt;
		unsigned int threshold_fdt;

	public:
		bool prefetch_enabled;
		TLBHierarchy(String mmu_name, Core *core, MemoryManager *memory_manager, ShmemPerfModel *shmem_perf_model);
		~TLBHierarchy();
		TLBSubsystem getTLBSubsystem() { return tlbLevels; }
		TLBSubsystem getDataPath() { return data_path; }
		TLBSubsystem getInstructionPath() { return instruction_path; }
		bool isPrefetchEnabled() { return prefetch_enabled; }
		int getNumLevels() { return numLevels; }
		int predictPagesize(IntPtr eip);
		void predictionResult(IntPtr eip, bool success);
		// TODO[ABC_agilt_tlb]
		bool isFreePrefetchEnabled() { return use_free; }
		bool isSamplerEnabled() { return use_sampler; }
		void increaseFDT(int index) {
			if (index == 0)
				return;
			index = (index < 0) ? 7 + index : 6 + index;
			if (FDT[index] == max_fdt) {
				for (int i = 0; i <14; i++) {
					FDT[i] = FDT[i] >> 1;
				}
			}
			FDT[index]++;
		}
		bool checkFDT(int index) { 
			if (index == 0)
				return true;
			index = (index < 0) ? 7 + index : 6 + index;
			return FDT[index] > threshold_fdt; 
		}
	};

}

#endif

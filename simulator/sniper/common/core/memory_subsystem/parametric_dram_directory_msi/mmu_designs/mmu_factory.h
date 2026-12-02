#pragma once
#include "mmu.h"
#include "mmu_base.h"
#include "mmu_pomtlb.h"
#include "mmu_range.h"
#include "mmu_utopia.h"
#include "mmu_spec.h"
#include "mmu_virt.h"
#include "mmu_victima.h"
#include "mmu_anchor.h"
#include "mmu_spot.h"
#include "mmu_asap.h"
#include "mmu_virt_victima.h"
#include "config.hpp"


namespace ParametricDramDirectoryMSI
{
    class MMUFactory
    {
    public:
        static MemoryManagementUnitBase *createMemoryManagementUnit(String type, Core *core, MemoryManager *memory_manager, ShmemPerfModel *shmem_perf_model, String name, MemoryManagementUnitBase *nested_mmu = nullptr)
        {

			if (type == "default") // Baseline MMU design
			{
				std::cerr << "DEFAULT MMU " << type << std::endl;
				return new MemoryManagementUnit(core, memory_manager, shmem_perf_model, name, nested_mmu);
			}
			else if (type == "victima") // TODO[ABC_VICTIMA] 
			{
				std::cerr << "VICTIMA MMU " << type << std::endl;
				return new MemoryManagementUnitVictima(core, memory_manager, shmem_perf_model, name, nested_mmu);
			}
			else if (type == "anchor") // TODO[Anchor]
			{
				std::cerr << "ANCHOR MMU " << type << std::endl;
				return new MemoryManagementUnitAnchor(core, memory_manager, shmem_perf_model, name, nested_mmu);
			}
			else if (type == "asap") // TODO[Anchor]
			{
				std::cerr << "ASAP MMU " << type << std::endl;
				return new MemoryManagementUnitAsap(core, memory_manager, shmem_perf_model, name, nested_mmu);
			}
			else if (type == "spot") // TODO[SPOT]
			{
				std::cerr << "DEFAULT MMU " << type << std::endl;
				return new MemoryManagementUnitSpot(core, memory_manager, shmem_perf_model, name, nested_mmu);
			}
			else if (type == "utopia") // Kanellopoulos et al. MICRO 2023
			{
				return new MemoryManagementUnitUtopia(core, memory_manager, shmem_perf_model, name, nested_mmu);
			}
			else if (type == "pomtlb") // Zu et al. ISCA 2017
			{
				return new MemoryManagementUnitPOMTLB(core, memory_manager, shmem_perf_model, name, nested_mmu);
			}
			else if (type == "spec") // SpecTLB ISCA 2011
			{
				return new MemoryManagementUnitSpec(core, memory_manager, shmem_perf_model, name, nested_mmu);
			}
			else if (type == "range") // Karakostas et al. ISCA 2015
			{
				return new RangeMMU(core, memory_manager, shmem_perf_model, name, nested_mmu);
			}
			else if (type == "virt") // Baseline virtualized MMU design
			{
				std::cerr << "VIRT MMU " << type << std::endl;
				return new MemoryManagementUnitVirt(core, memory_manager, shmem_perf_model, name, nested_mmu);
			}
			else if (type == "virt_victima") // Baseline virtualized MMU design TODO[ABC_VIRT_VICIMA]
			{
				std::cerr << "VIRT VICTIMA MMU " << type << std::endl;
				return new MemoryManagementUnitVirtVictima(core, memory_manager, shmem_perf_model, name, nested_mmu);
			}
			else
			{
				std::cerr << "Invalid MMU type: " << type << std::endl;
				abort();
			}
		}
	};
}

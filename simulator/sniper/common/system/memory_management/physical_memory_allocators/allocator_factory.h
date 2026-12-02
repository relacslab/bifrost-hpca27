#pragma once
#include "baseline_allocator.h"
#include "reserve_thp.h"
#include "simulator.h"
#include "eager_paging.h"
#include "config.hpp"
#include "physical_memory_allocator.h"

// TODO[ABC_mTHP]
#include "reserve_mthp.h"
#include "reserve_huge_mthp.h"
#include "reserve_thp_mthp.h"
#include "recursive_mthp.h"
#include "ca_paging.h"
#include "gtsm_allocator.h"
#include "dpt_allocator.h"
#include "dpt_recursive_mthp.h"

class AllocatorFactory
{
public:
    static PhysicalMemoryAllocator* createAllocator(String mimicos_name){

        String allocator_name = Sim()->getCfg()->getString("perf_model/"+mimicos_name+"/memory_allocator_name");
        String allocator_type = Sim()->getCfg()->getString("perf_model/"+mimicos_name+"/memory_allocator_type");

        int memory_size = Sim()->getCfg()->getInt("perf_model/"+allocator_name+"/memory_size");
        int kernel_size = Sim()->getCfg()->getInt("perf_model/"+allocator_name+"/kernel_size");

        std::cout << "[MimicOS] Kernel size in MB: " << kernel_size << std::endl;

        if (allocator_type == "baseline"){ // Baseline allocator that uses a buddy system
 
            String frag_type = Sim()->getCfg()->getString("perf_model/"+allocator_name+"/frag_type");
            int max_order = Sim()->getCfg()->getInt("perf_model/"+allocator_name+"/max_order");
            return new BaselineAllocator(allocator_name, memory_size, max_order, kernel_size, frag_type);
        
        }
	else if (allocator_type == "dpt"){ // Baseline allocator that uses a buddy system
 
            String frag_type = Sim()->getCfg()->getString("perf_model/"+allocator_name+"/frag_type");
            int max_order = Sim()->getCfg()->getInt("perf_model/"+allocator_name+"/max_order");
            return new DptAllocator(allocator_name, memory_size, max_order, kernel_size, frag_type);
        }
        else if (allocator_type == "dpt_recursive_mthp"){ // Based on FreeBSD's reservation-based THP allocator

            String frag_type = Sim()->getCfg()->getString("perf_model/"+allocator_name+"/frag_type");
            int max_order = Sim()->getCfg()->getInt("perf_model/"+allocator_name+"/max_order");
            float threshold_for_promotion = Sim()->getCfg()->getFloat("perf_model/"+allocator_name+"/threshold_for_promotion");
            int mthp_size = Sim()->getCfg()->getInt("perf_model/"+allocator_name+"/mthp_size");
            return new DptRecursivemTHPAllocator(allocator_name, memory_size, max_order, kernel_size, frag_type, threshold_for_promotion, mthp_size);
        }
	else if (allocator_type == "gtsm"){ // Baseline allocator that uses a buddy system
 
            String frag_type = Sim()->getCfg()->getString("perf_model/"+allocator_name+"/frag_type");
            int max_order = Sim()->getCfg()->getInt("perf_model/"+allocator_name+"/max_order");
            return new GtsmAllocator(allocator_name, memory_size, max_order, kernel_size, frag_type);
        
        }
        else if (allocator_type == "reserve_thp"){ // Based on FreeBSD's reservation-based THP allocator

            String frag_type = Sim()->getCfg()->getString("perf_model/"+allocator_name+"/frag_type");
            int max_order = Sim()->getCfg()->getInt("perf_model/"+allocator_name+"/max_order");
            float threshold_for_promotion = Sim()->getCfg()->getFloat("perf_model/"+allocator_name+"/threshold_for_promotion");
            return new ReservationTHPAllocator(allocator_name, memory_size, max_order,kernel_size,frag_type, threshold_for_promotion);

        }
	// TODO[THP_MTHP] : add THP_MTHP
        else if (allocator_type == "reserve_thp_mthp"){ // Based on FreeBSD's reservation-based THP allocator

            String frag_type = Sim()->getCfg()->getString("perf_model/"+allocator_name+"/frag_type");
            int max_order = Sim()->getCfg()->getInt("perf_model/"+allocator_name+"/max_order");
            float threshold_for_promotion = Sim()->getCfg()->getFloat("perf_model/"+allocator_name+"/threshold_for_promotion");
	    String mthp_name = Sim()->getCfg()->getString("perf_model/"+mimicos_name+"/sub_memory_allocator_name");
            int mthp_size = Sim()->getCfg()->getInt("perf_model/"+allocator_name+"/mthp_size");
            return new ReservationTHPmTHPAllocator(allocator_name, memory_size, max_order, kernel_size, frag_type, threshold_for_promotion, mthp_name, mthp_size);
        }
	// TODO[THP_MTHP] : add THP_MTHP
        else if (allocator_type == "recursive_mthp"){ // Based on FreeBSD's reservation-based THP allocator

            String frag_type = Sim()->getCfg()->getString("perf_model/"+allocator_name+"/frag_type");
            int max_order = Sim()->getCfg()->getInt("perf_model/"+allocator_name+"/max_order");
            float threshold_for_promotion = Sim()->getCfg()->getFloat("perf_model/"+allocator_name+"/threshold_for_promotion");
            int mthp_size = Sim()->getCfg()->getInt("perf_model/"+allocator_name+"/mthp_size");
            return new RecursivemTHPAllocator(allocator_name, memory_size, max_order, kernel_size, frag_type, threshold_for_promotion, mthp_size);
        }
	// TODO[ABC_mTHP] : add mTHP
        else if (allocator_type == "reserve_mthp"){ // Based on FreeBSD's reservation-based THP allocator

            String frag_type = Sim()->getCfg()->getString("perf_model/"+allocator_name+"/frag_type");
            int max_order = Sim()->getCfg()->getInt("perf_model/"+allocator_name+"/max_order");
            float threshold_for_promotion = Sim()->getCfg()->getFloat("perf_model/"+allocator_name+"/threshold_for_promotion");
            int mthp_size = Sim()->getCfg()->getInt("perf_model/"+allocator_name+"/mthp_size");
            return new ReservationmTHPAllocator(allocator_name, memory_size, max_order,kernel_size,frag_type, threshold_for_promotion, mthp_size);

        }
	// TODO[ABC_mTHP] : add mTHP
        else if (allocator_type == "reserve_huge_mthp"){ // Based on FreeBSD's reservation-based THP allocator

            String frag_type = Sim()->getCfg()->getString("perf_model/"+allocator_name+"/frag_type");
            int max_order = Sim()->getCfg()->getInt("perf_model/"+allocator_name+"/max_order");
            float threshold_for_promotion = Sim()->getCfg()->getFloat("perf_model/"+allocator_name+"/threshold_for_promotion");
            int mthp_size = Sim()->getCfg()->getInt("perf_model/"+allocator_name+"/mthp_size");
            return new ReservationHugemTHPAllocator(allocator_name, memory_size, max_order,kernel_size,frag_type, threshold_for_promotion, mthp_size);

        }
        else if (allocator_type == "utopia"){ // Based on [Kanellopoulos+  MICRO '23]

            String frag_type = Sim()->getCfg()->getString("perf_model/"+allocator_name+"/frag_type");
            int max_order = Sim()->getCfg()->getInt("perf_model/"+allocator_name+"/max_order");
            return new Utopia(allocator_name, memory_size, max_order, kernel_size, frag_type);

        }
        else if (allocator_type == "eager_paging"){
            String frag_type = Sim()->getCfg()->getString("perf_model/"+allocator_name+"/frag_type");
            int max_order = Sim()->getCfg()->getInt("perf_model/"+allocator_name+"/max_order");
            return new EagerPagingAllocator(allocator_name, memory_size, max_order, kernel_size, frag_type);
        }
        else if (allocator_type == "ca_paging"){
            String frag_type = Sim()->getCfg()->getString("perf_model/"+allocator_name+"/frag_type");
            int max_order = Sim()->getCfg()->getInt("perf_model/"+allocator_name+"/max_order");
       	    kernel_size = Sim()->getCfg()->getInt("perf_model/"+allocator_name+"/kernel_size");
            std::cout << "[MimicOS] Memory size in MB: " << memory_size << std::endl;
            return new ContiguousAwareAllocator(allocator_name, memory_size, max_order, kernel_size, frag_type);
        }
        else{
            std::cout << "[Sniper] Allocator not found, allocator_type is not " << allocator_type << std::endl;
            return nullptr;
        }
    }
};

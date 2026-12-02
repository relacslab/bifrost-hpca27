#pragma once

#include <vector>
#include <tuple>
#include <string>
#include <fstream>
#include <iostream>
#include "fixed_types.h"
#include "vma.h"

class Buddy{

public:

    // TODO[ABC_mTHP] : store mTHP size
    Buddy(int memory_size, int max_order, int kernel_size, String frag_type, int mthp_size = 512);
    void fragmentMemory(double target_fragmentation, int free_hp = 0);
    void fragmentMemoryWithHole(double target_fragmentation, int free_hp = 0, int num_hole = 1);	// TODO[Bifrost] : Fragment the memory with holes
    UInt64 allocate(UInt64 size, UInt64 address, UInt64 core_id);
    std::pair<IntPtr,int> allocate_contiguous(UInt64 size, UInt64 core_id);
    std::tuple<UInt64, UInt64, bool, UInt64> reserve_2mb_page(UInt64 address, UInt64 core_id);
    std::tuple<UInt64, UInt64, bool, UInt64> reserve_page(UInt64 address, UInt64 core_id, UInt64 log2_page_size);
    void free(UInt64 start, UInt64 end);

    double getAverageSizeRatio();
    double getLargePageRatio();
    // TODO[ABC_mTHP] : store mTHP size
    double getSuperPageRatio();

    int getFreePages() { return m_free_pages; }
    int getTotalPages() { return m_total_pages; }

private: 
    int m_memory_size;
    int m_max_order;
    int m_kernel_size;
    String m_frag_type;
    double m_frag_factor;

    // TODO[ABC_mTHP] : store mTHP size
    int mthp_size;
    int log2_mthp_size;
    int frag_mthp_size;
    int log2_frag_mthp_size;

    UInt64 m_total_pages;
    // TODO[ABC_mTHP] : store mTHP size
    UInt64 m_super_pages;
    UInt64 m_free_pages;
    std::ofstream log_file;
    std::string log_file_name;
    
    // TODO[ABC_Recursive_mTHP] : store Recursvie mTHP size
    UInt64 m_rsuper_pages[13];

    std::vector<std::vector<std::tuple<UInt64, UInt64, bool, UInt64>>> free_list;

    double (Buddy::*frag_fun)();

};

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

    Buddy(int memory_size, int max_order, int kernel_size, String frag_type);
    void fragmentMemory(double target_fragmentation, int free_hp = 0);
    UInt64 allocate_contiguous(UInt64 address, UInt64 vma_start, UInt64 vma_end, UInt64 core_id);
    void free(UInt64 start, UInt64 end);

    int getFreePages() { return m_free_pages; }
    int getTotalPages() { return m_total_pages; }

private: 
    int m_memory_size;
    int m_max_order;
    int m_kernel_size;

    String m_frag_type;
    double m_frag_factor;

    UInt64 m_total_pages;
    UInt64 m_free_pages;

    std::ofstream log_file;
    std::string log_file_name;
    
    // <start_address, final_address>
    std::vector<std::tuple<UInt64, UInt64>> contiguous_map;
    UInt64 next_fit_idx;

    // for 4KB empty page
    std::vector<std::tuple<UInt64>> small_map;

    // <start_virtual_address, final_virtual_address, start_physical_address>
    std::vector<std::tuple<UInt64, UInt64, UInt64>> vma_map;

    double (Buddy::*frag_fun)();

};

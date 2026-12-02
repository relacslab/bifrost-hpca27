
#pragma once
#include "physical_memory_allocator.h"
#include "page_fault_handler_base.h"
#include <iostream>
#include <fstream>
using namespace std;

class PageFaultHandler : public PageFaultHandlerBase
{
    private:
        PhysicalMemoryAllocator *allocator;
        bool is_guest;
        String name;
        std::ofstream log_file;
        std::string log_file_name;
	// TODO[ABC_rg_allocator] : contiguous allocation
	bool rg_allocator;
	int coalescing_factor;
    public:
        PageFaultHandler(PhysicalMemoryAllocator *allocator, String name, bool is_guest_, bool rg_allocator_ = false,
			int coalescing_factor_ = 1);
        ~PageFaultHandler();

        void allocatePagetableFrames(UInt64 address, UInt64 core_id, UInt64 ppn, int page_size, int frame_number);
        void handlePageFault(UInt64 address, UInt64 core_id, int frames);
};

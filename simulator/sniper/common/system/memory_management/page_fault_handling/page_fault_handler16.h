
#pragma once
#include "physical_memory_allocator.h"
#include "page_fault_handler_base.h"
#include <iostream>
#include <fstream>
using namespace std;

class PageFaultHandler16 : public PageFaultHandlerBase
{
    private:
        PhysicalMemoryAllocator *allocator;
        bool is_guest;
        String name;
        std::ofstream log_file;
        std::string log_file_name;
    public:
        PageFaultHandler16(PhysicalMemoryAllocator *allocator, String name, bool is_guest_);
        ~PageFaultHandler16();

        void allocatePagetableFrames(UInt64 address, UInt64 core_id, UInt64 ppn, int page_size, int frame_number);
        void handlePageFault(UInt64 address, UInt64 core_id, int frames);
};

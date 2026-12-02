

#include <cassert>


#include "ca_paging_fault_handler.h"
#include "physical_memory_allocator.h"
#include "simulator.h"
#include "thread.h"
#include "core_manager.h"
#include "mimicos.h"
#include "instruction.h"

//#define DEBUG

ContiguousAwareFaultHandler::ContiguousAwareFaultHandler(PhysicalMemoryAllocator *allocator): PageFaultHandlerBase(allocator)
{  
    log_file_name = "ca_paging_fault_handler.log";
    log_file_name = std::string(Sim()->getConfig()->getOutputDirectory().c_str()) + "/" + log_file_name;
    // log_file is not opened: the page fault log is disabled to save disk space

}

ContiguousAwareFaultHandler::~ContiguousAwareFaultHandler()
{
}

void ContiguousAwareFaultHandler::allocatePagetableFrames(UInt64 address, UInt64 app_id, UInt64 ppn, int page_size, int frame_number)
{
    // First lets ask the page table if new frames are needed
    #ifdef DEBUG
        log_file << "[EAGER_PF_HANDLER] Allocating page table frames: " << frame_number << std::endl;
    #endif
    int page_table_frames = frame_number;


    std::vector<UInt64> frames;
    for (int i = 0; i < page_table_frames; i++)
    {
    
        UInt64 frame = allocator->handle_page_table_allocations(4096);
        #ifdef DEBUG
            log_file << "[EAGER_PF_HANDLER] Giving away page table frame: " << frame << std::endl;
        #endif
        if (frame == static_cast<UInt64>(-1))
        {
            // We are out of memory
            assert (false);

        }
        
        frames.push_back(frame);
    }


    int frames_used = Sim()->getMimicOS()->getPageTable(app_id)->updatePageTableFrames(address, app_id, ppn, page_size, frames);

    #ifdef DEBUG
        log_file << "[EAGER_PF_HANDLER] Page table frames used: " << frames_used << std::endl;
    #endif

    for (int i = 0; i < (page_table_frames - frames_used); i++)
    {
        allocator->handle_page_table_deallocations(4096);
    }
    // Now lets update the page table with the new frames



    return;

} 



void ContiguousAwareFaultHandler::handlePageFault(UInt64 address, UInt64 app_id, int frames)
{
    // Now lets try to allocate the page
    // The allocator will return a pair with the address and the size of the page
#ifdef DEBUG
    log_file << "[EAGER_PF_HANDLER] Handling page fault for address: " << address << " for app: " << app_id << std::endl;
    log_file << "[EAGER_PF_HANDLER] We need to allocate: " << frames << " frames" << std::endl;
#endif

    // Find the VMA that contains the address

    std::vector<VMA> vma_list = Sim()->getMimicOS()->getVMA(app_id);
    VMA final_vma(0,0);
    for (UInt32 i = 0; i < vma_list.size(); i++)
    {
        if (address >= vma_list[i].getBase() && address < vma_list[i].getEnd())
        {
#ifdef DEBUG_MMU
            log_file << "VMA found for address: " << address << " in VMA: " << vma_list[i].getBase() << " - " << vma_list[i].getEnd() << std::endl;
#endif  
            final_vma = vma_list[i];
            break;
        }
    }

    UInt64 allocate_address = allocator->allocate_contiguous(address, final_vma.getBase() >> 12, final_vma.getEnd() >> 12, app_id);
    int page_size = 12;
    allocatePagetableFrames(address, app_id, allocate_address, page_size, frames);

    return;
}

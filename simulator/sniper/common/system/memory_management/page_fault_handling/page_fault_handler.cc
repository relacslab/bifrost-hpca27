#include "page_fault_handler.h"
#include "physical_memory_allocator.h"
#include "simulator.h"
#include "thread.h"
#include "core_manager.h"
#include "mimicos.h"
#include "instruction.h"
#include <cassert>
    
// #define DEBUG

PageFaultHandler::PageFaultHandler(PhysicalMemoryAllocator *allocator, String name_, bool is_guest_, bool rg_allocator_, int coalescing_factor_): PageFaultHandlerBase(allocator)
{  
    this->allocator = allocator;
    is_guest = is_guest_;
    name = name_;
    // TODO[ABC_rg_allocator] : contiguouse allocation
    rg_allocator = rg_allocator_;
    coalescing_factor = coalescing_factor_;
    
    log_file_name = std::string(name.c_str()) + ".page_fault_handler.log";
    log_file_name = std::string(Sim()->getConfig()->getOutputDirectory().c_str()) + "/" + log_file_name;
    // log_file is not opened: the page fault log is disabled to save disk space

}

PageFaultHandler::~PageFaultHandler()
{
}

void PageFaultHandler::allocatePagetableFrames(UInt64 address, UInt64 core_id, UInt64 ppn, int page_size, int frame_number)
{
    // First lets ask the page table if new frames are needed
    #ifdef DEBUG
        log_file << "[PF_HANDLER] Allocating page table frames: " << frame_number << std::endl;
    #endif
    int page_table_frames = frame_number;

    #ifdef DEBUG
        log_file << "[PF_HANDLER] Current kernel start address: " << allocator->getKernelStartAddress() << std::endl;
    #endif

    std::vector<UInt64> frames;
    for (int i = 0; i < page_table_frames; i++)
    {
    
        UInt64 frame = allocator->handle_page_table_allocations(4096);
        #ifdef DEBUG
            log_file << "[PF_HANDLER] Giving away page table frame: " << frame << std::endl;
        #endif
        if (frame == static_cast<UInt64>(-1))
        {
            // We are out of memory
            assert (false);

        }
        
        frames.push_back(frame);
    }

    #ifdef DEBUG
        log_file << "[PF_HANDLER] Current kernel start address after frame allocation: " << allocator->getKernelStartAddress() << std::endl;
    #endif

    Core* core_faulter = Sim()->getCoreManager()->getCoreFromID(core_id);
    Thread* thread_faulter = core_faulter->getThread();

    int app_id_faulter = thread_faulter->getAppId();

    MimicOS* os;
    if (is_guest) {
        os = Sim()->getMimicOS_VM();
    }
    else {
        os = Sim()->getMimicOS();
    }

    int frames_used = os->getPageTable(app_id_faulter)->updatePageTableFrames(address, core_id, ppn, page_size, frames);

    #ifdef DEBUG
        log_file << "[PF_HANDLER] Page table frames used: " << frames_used << std::endl;
    #endif

    for (int i = 0; i < (page_table_frames - frames_used); i++)
    {
        allocator->handle_page_table_deallocations(4096);
    }
    #ifdef DEBUG
        log_file << "[PF_HANDLER] Deallocated page table frames: " << (page_table_frames - frames_used) << std::endl;
        log_file << "[PF_HANDLER] New kernel start address after frame deallocation: " << allocator->getKernelStartAddress() << std::endl;
    #endif
    // Now lets update the page table with the new frames



    return;


} 



void PageFaultHandler::handlePageFault(UInt64 address, UInt64 core_id, int frames)
{

    // Now lets try to allocate the page
    // The allocator will return a pair with the address and the size of the page
#ifdef DEBUG
    log_file << "[PF_HANDLER] Handling page fault for address: " << address << " for core: " << core_id << std::endl;
    log_file << "[PF_HANDLER] We need to allocate: " << frames << " frames" << std::endl;
#endif

    std::pair<UInt64, UInt64> allocation_result = allocator->allocate(4096, address, core_id, false);
#ifdef DEBUG
    log_file << "[PF_HANDLER] Allocate: " << address << std::endl;
#endif

    //Next lets try to allocate the page table frames
    // This function will return if no frames are needed
    int page_size = allocation_result.second;
    allocatePagetableFrames(address, core_id, allocation_result.first, page_size, frames);

    // TODO[rg_allocator]
    if (rg_allocator) {
	int rg_size = 8 * coalescing_factor;
	if (rg_size >= 512)
		rg_size = 512;
	// TODO[rg_allocator] : for merge RG
	if (rg_size < 64)
		rg_size = 64;

	UInt64 offset = address;
	if (page_size < 21)
		offset = offset >> 12;
	else
		offset = offset >> 21;

        UInt64 cg_index = (offset % rg_size) / coalescing_factor;
        UInt64 start_offset = offset - cg_index * coalescing_factor;
        UInt64 total_index = (coalescing_factor < 8) ? 8 * (8 / coalescing_factor) : 8;

	for (UInt64 now_index = 0; now_index < total_index; now_index++) {
		if ((page_size == 12) || (page_size == 21))
			break;
		if (now_index == cg_index)
			continue;
		if (now_index * coalescing_factor >= 512)
			break;

		UInt64 now_address = (start_offset + now_index * coalescing_factor);
		if (page_size < 21)
			now_address = now_address << 12;
		else
			now_address = now_address << 21;
#ifdef DEBUG
		log_file << "[PF_HANDLER] Handling page fault for address: " << address << " for core: " << core_id << std::endl;
		log_file << "[PF_HANDLER] Handling page fault for address(rg_allocator): " << now_address << " for core: " << core_id << std::endl;
#endif
		std::pair<UInt64, UInt64> allocation_result = allocator->allocate(4096, now_address, core_id, false);

#ifdef DEBUG
    log_file << "[PF_HANDLER] Allocate: " << now_address << std::endl;
#endif
	    	page_size = allocation_result.second;
	    	allocatePagetableFrames(now_address, core_id, allocation_result.first, page_size, frames);
	}
    }

    // If the page is allocated, return
    return;
}

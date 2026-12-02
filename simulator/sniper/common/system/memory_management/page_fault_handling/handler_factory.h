// Create a factory class for page fault handlers
# pragma once
# include "page_fault_handler.h"
# include "page_fault_handler64.h"
# include "page_fault_handler16.h"
# include "page_fault_handler8.h"
# include "utopia_page_fault_handler.h"
# include "eager_paging_fault_handler.h"
# include "ca_paging_fault_handler.h"
# include "physical_memory_allocator.h"
# include "page_fault_handler_base.h"
# include <string>


class HandlerFactory {

    public:
        // Create a page fault handler
	// TODO[ABC_rg_allocator]
        static PageFaultHandlerBase* createHandler(String handlerType, PhysicalMemoryAllocator *allocator, String name, bool is_guest, bool rg_allocator, int coalescing_factor) {

            if (handlerType == "default") {
		// TODO[ABC_rg_allocator]
                return new PageFaultHandler(allocator, name, is_guest, rg_allocator, coalescing_factor);
            } else if (handlerType == "arm16") {
                return new PageFaultHandler16(allocator, name, is_guest);
            } else if (handlerType == "arm64") {
                return new PageFaultHandler64(allocator, name, is_guest);
            } else if (handlerType == "sparc") {
                return new PageFaultHandler8(allocator, name, is_guest);
            } else if (handlerType == "utopia") {
                return new UtopiaPageFaultHandler(allocator);
            } else if (handlerType == "eager_paging") {
                return new EagerPagingFaultHandler(allocator);
            } else if (handlerType == "ca_paging") {
                return new ContiguousAwareFaultHandler(allocator);
            }
              else {
                return NULL;
            }
        }
};

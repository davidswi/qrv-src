/*
 * RISC-V pageman_init_mem — initialize the virtual memory manager.
 *
 * Phase 0 (kernel init): set up physical allocator, page size list,
 *   user boundary address, and xfer slots.
 * Phase 1 (taskman init): background processing startup.
 *
 * This is the RISC-V counterpart of x86_64/pageman_init_mem.c.
 * Much simpler because there's no PAE/PSE/MTRR to deal with.
 */

#include "pageman.h"

/* Global variables referenced by generic memmgr code */
struct xfer_slots *xfer_slot;

void pageman_init_mem(int phase)
{
    if (phase != 0) {
        pa_start_background();
        fault_init();
        return;
    }

    /*
     * Sv39 supports 4K base pages and 2M megapages.
     * Set the page size list (largest first, zero-terminated).
     */
    pgszlist[0] = 2 * 1024 * 1024;     /* 2M megapage */
    pgszlist[1] = __PAGESIZE;           /* 4K base page */

    user_boundary_addr = CPU_USER_VADDR_END;

    pgtbl_init();

    /* 1 colour — RISC-V has no cache colouring issues */
    pa_init(1);

    /* Allocate per-CPU xfer slot descriptors */
    if (!(xfer_slot = _scalloc(_syspage_ptr->num_cpu * sizeof *xfer_slot)))
        crash();

    /*
     * NYI: partition the MAP_BASE..MAP_BASE+MAP_SIZE region among CPUs
     * for cross-address-space data transfer (message passing xfer).
     * For now the slots are zeroed — xfer will use identity mapping.
     */
}

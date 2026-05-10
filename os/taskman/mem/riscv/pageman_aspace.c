/*
 * RISC-V pageman_aspace — switch to a process's Sv39 address space.
 *
 * Writes the satp CSR with the process's root page table PPN and
 * flushes the TLB.  Called from __ker_exit (on every context switch)
 * and from message passing (SWITCH_ASPACE) when transferring data
 * between address spaces.
 *
 * License: Apache 2.0 + QNX QCL 2.0
 */

#include "pageman.h"
#include <cpu_inline.h>

void pageman_aspace(tProcess *actprp, tProcess **pactprp)
{
    tAddress *adp;

    if ((adp = actprp->memory) != NULL) {
        /*
         * Build satp value:
         *   [63:60] = mode (8 = Sv39)
         *   [59:44] = ASID
         *   [43:0]  = PPN (ptroot_paddr >> 12)
         */
        uint64_t satp = (uint64_t)SATP_SV39
                      | ((uint64_t)adp->cpu.asid << 44)
                      | (adp->cpu.ptroot_paddr >> PGSHIFT);

        InterruptDisable();
        w_satp(satp);
        sfence_vma();
        *pactprp = actprp;
        InterruptEnable();
    }
}

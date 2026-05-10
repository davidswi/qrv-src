/*
 * RISC-V CPU initialization.
 *
 * init_traps — set stvec to point to __strap_entry
 * init_cpu   — per-CPU initialization (SIE, SUM)
 * cpu_interrupt_init — placeholder (no dynamic codegen on RISC-V)
 *
 * License: Apache 2.0
 */

#include <startup.h>
#include <cpu_inline.h>
#include <sbi.h>

extern void __strap_entry(void);

/*
 * init_traps - set up the RISC-V trap vector.
 *
 * Points stvec to our trap handler so that any S-mode
 * exception or interrupt is dispatched properly.
 */
void init_traps(void)
{
    w_stvec((uint64_t)__strap_entry);
}

/*
 * init_cpu - CPU-specific initialization.
 *
 * Called once per CPU from kernel_init() after all other init is done.
 * On x86 this sets up TSS, segment registers, SYSENTER MSRs, etc.
 * For RISC-V there's much less to do.
 */
void init_cpu(void)
{
    /* Enable supervisor software interrupts (IPI reception) on boot CPU */
    w_sie(r_sie() | SIE_SSIE);

    /*
     * Set SUM (Supervisor User Memory access) so S-mode code can
     * access pages marked with PTE_U.  Needed because the process
     * loader thread runs in S-mode but must read/write user pages
     * (e.g. ELF segments, interpreter path) mapped with PTE_U.
     */
    w_sstatus(r_sstatus() | SSTATUS_SUM);
}

/*
 * cpu_interrupt_init - generate/initialize interrupt dispatch code.
 *
 * On x86 this dynamically generates interrupt entry stubs.
 * RISC-V uses a single trap vector with cause-based dispatch,
 * so there's no dynamic codegen needed.
 */
void cpu_interrupt_init(unsigned num_levels)
{
    /* Nothing to do for RISC-V — no dynamic interrupt codegen */
    (void)num_levels;
}

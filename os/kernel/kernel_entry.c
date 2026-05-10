/*
 * QRV Operating System: adaptation of QNX 6.4.1 for 64-bit RISC-V and x86_64.
 *
 * Original copyright:
 *     (c) 2008 QNX Software Systems Ltd. All rights reserved.
 *     SPDX-License-Identifier: QNX-QCL-2.0
 *
 * Modifications copyright:
 *     (c) 2020-2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 *     SPDX-License-Identifier: Apache-2.0
 *
 * See the Licenses/ directory at the project top for license texts.
 */

#include "externs.h"
#include "ksymtab.h"
#include <sys/storage.h>
#include <paging.h>

int _Multi_threaded;

EXPORT_SYMBOL(num_processors);

static char *local_envv[16];

static void syspage_init()
{
    unsigned i;
    struct cpupage_entry *cpupage;
    struct kdebug_callback *kdcall;

    _syspage_ptr->num_cpu = (_Uint16t)min_uint((unsigned)PROCESSORS_MAX, _syspage_ptr->num_cpu);
    num_processors = _syspage_ptr->num_cpu;

    __cpu_flags = SYSPAGE_ENTRY(cpuinfo)->flags;

    privateptr = SYSPAGE_ENTRY(system_private);

    if ((kdcall = privateptr->kdebug_call) != NULL) {
        kdextra = kdcall->extra;
    }

    /*
     * kern_cpupageptr was set by startup as a PA (identity-mapped).
     * Convert to high VA so it's dereferenceable in kernel context.
     */
    _cpupage_ptr = cpupage = (struct cpupage_entry *)
        ((uintptr_t)privateptr->kern_cpupageptr + KERNEL_VIRT_BASE);
    cpupage->tls = &intr_tls;
    {
        extern unsigned hart_ids[];
        extern unsigned board_smp_num_cpu(void);
        extern uint64_t _boot_a0;

        /*
         * Set boot_cpunum HERE, not in kernel_init (which runs later).
         * syspage_init must know the boot hart to build cpupageptr correctly.
         */
        boot_cpunum = (unsigned)_boot_a0;

        /*
         * Rebuild hart_ids[0..num_processors-1] with boot hart at [0].
         * The FDT-populated list may have any ordering, and with -P N
         * the boot hart may be beyond index N-1.
         */
        {
            unsigned fdt_count = board_smp_num_cpu();
            unsigned fdt_harts[PROCESSORS_MAX];
            unsigned idx = 1;

            for (unsigned k = 0; k < fdt_count && k < PROCESSORS_MAX; k++)
                fdt_harts[k] = hart_ids[k];

            hart_ids[0] = boot_cpunum;
            for (unsigned k = 0; k < fdt_count && idx < num_processors; k++) {
                if (fdt_harts[k] != boot_cpunum)
                    hart_ids[idx++] = fdt_harts[k];
            }
        }

        for (i = 0; i < num_processors; ++i) {
            unsigned cpu = hart_ids[i];
            cpupageptr[cpu] = cpupage;
            cpupage->syspage = privateptr->user_syspageptr;
            cpupage->cpu = cpu;
            cpupage = (void *) ((uint8_t *) cpupage + privateptr->cpupage_spacing);
        }
        /*
         * Update the early TLS (tp still points to it) to reference
         * the real cpupage.  get_cpunum() now returns the correct value
         * through the TLS → cpupage → cpu path.
         */
        {
            struct _thread_local_storage *tls;
            __asm__ volatile("mv %0, tp" : "=r"(tls));
            tls->__reserved2[0] = cpupageptr[boot_cpunum];
        }
    }

    /*
     * kercallptr must be a user-accessible address: cpu_force_thread_destroyall
     * sets a U-mode thread's PC here so that sret executes the ecall.
     * Points to the dedicated kercall trampoline page (R+X, separate from syspage).
     */
    kercallptr = (void *)QRV_KERCALL_UADDR;

    qtimeptr = SYSPAGE_ENTRY(qtime);

    intrinfoptr = SYSPAGE_ENTRY(intrinfo);
    intrinfo_num = _syspage_ptr->intrinfo.entry_size / sizeof(*intrinfoptr);

    cpu_syspage_init();
}

/*
 * kernel_entry — called by startup_entry() after syspage is built and MMU
 * has been switched to high VA.  Converts the syspage PA to its high-VA
 * address, then calls kernel_init() to initialize all kernel subsystems.
 */
void kernel_entry(struct syspage_entry *sysp)
{
    /*
     * Startup passes the syspage as a PA (it was built before VA switch).
     * Convert to high VA so SYSPAGE_ENTRY() pointer arithmetic works.
     */
    _syspage_ptr = (struct syspage_entry *)((uintptr_t)sysp + KERNEL_VIRT_BASE);

    DBGOUT("Kernel entry: sysp=%p (PA %p)\n", _syspage_ptr, sysp);

    DBGOUT("syspage_init...\n");
    syspage_init();
    DBGOUT("syspage_init done\n");

    set_inkernel_init(INKERNEL_NOW | INKERNEL_LOCK);

    local_envv[0] = 0;

    // allow override of the tick multiplier.
    if (qtimeptr->rr_interval_mul != 0) {
        rr_interval_mul = qtimeptr->rr_interval_mul;
    }

    DBGOUT("\nCalling kernel_init: argc=%d\n", _argc);

    kernel_init(_argc, _argv, local_envv);
}

void __exit(int status)
{
    (void) ThreadDestroy_r(0, -1, (void *)(long)status);
#ifdef __GNUC__
    for (;;) {
        /* nothing to do */
    }
#endif
}

void _exit(int status)
{
    __exit(status);
#ifdef __GNUC__
    for (;;) {
        /* nothing to do */
    }
#endif
}

void exit(int status)
{
    _exit(status);
#ifdef __GNUC__
    for (;;) {
        /* nothing to do */
    }
#endif
}

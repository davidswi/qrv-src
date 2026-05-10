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

//force recompile
#define KERDEFN

#include "externs.h"

/*
 * The actives[] array — one slot per CPU, holds the currently active thread.
 * NOT static: assembly code (_smpstart) needs the raw symbol via "la".
 * C code must use get/set_active_thread(); the symbol is NOT in any header.
 */
tThread *_actives[PROCESSORS_MAX];

tThread *get_active_thread(unsigned cpu)
{
    return _actives[cpu];
}

tThread *get_active_thread_chk(unsigned cpu)
{
    tThread *thp = _actives[cpu];
    if (__builtin_expect(thp == NULL, 0)) {
        kprintf("FATAL: actives[%u] is NULL\n", cpu);
        crash();
    }
    return thp;
}

void set_active_thread(unsigned cpu, tThread *thp)
{
    if (thp != NULL && (uintptr_t)thp < KERNEL_VIRT_BASE) {
        kprintf("BAD set_active_thread: cpu=%u thp=%p\n", cpu, (void *)thp);
        crash();
    }
    /* Catch user-process thread being activated with kernel-space PC.
     * Exclude loader threads (QRV_FLG_PROC_LOADING) — they legitimately
     * start with a kernel PC before ProcessStartup redirects to user. */
    if (thp != NULL && thp->process &&
        thp->process->pid > SYSMGR_PID &&
        !(thp->process->flags & QRV_FLG_PROC_LOADING) &&
        thp->reg.pc >= 0xffffffc000000000UL &&
        thp->state == STATE_RUNNING) {
        kprintf("MIXED THREAD! cpu=%u thp=%p tid=%d pid=%d pc=%lx caller=%lx\n",
                cpu, (void *)thp, thp->tid, thp->process->pid,
                (unsigned long)thp->reg.pc,
                (unsigned long)__builtin_return_address(0));
    }
    _actives[cpu] = thp;
}

EXT const uint8_t byte_log2[] = {
    0, 0, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3, 3,
    4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7
};

#ifdef CONFIG_KERNEL_MODULE_LOADER
#include "ksymtab.h"
EXPORT_SYMBOL(alives);
EXPORT_SYMBOL(memmgr);
EXPORT_SYMBOL(process_souls);
EXPORT_SYMBOL(procmgr);
EXPORT_SYMBOL(procmgr_scoid);
EXPORT_SYMBOL(procnto_prp);
EXPORT_SYMBOL(_syspage_ptr);
EXPORT_SYMBOL(user_boundary_addr);
EXPORT_SYMBOL(smp_dispatch_enabled);
#endif


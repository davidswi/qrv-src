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

int kdecl ker_sys_cpupage_get(tThread * act, struct kerargs_sys_cpupage_get *kap)
{
    intptr_t status;

    if (kap->index == CPUPAGE_ADDR) {
        status = (intptr_t) privateptr->user_cpupageptr;
    } else if (kap->index == CPUPAGE_SYSPAGE) {
        status = (intptr_t) privateptr->user_syspageptr;
    } else if (kap->index >= 0 && kap->index < CPUPAGE_MAX) {
        intptr_t *cpupage = (intptr_t *) cpupageptr[get_cpunum()];

        status = cpupage[kap->index];
    } else {
        return EINVAL;
    }
    lock_kernel();
    SETKSTATUS(act, status);
    return ENOERROR;
}

int kdecl ker_sys_cpupage_set(tThread * act, struct kerargs_sys_cpupage_set *kap)
{
    tProcess *prp;

    if (kap->index != CPUPAGE_PLS) {
        return EINVAL;
    }

    lock_kernel();
    act->process->pls = (void *) kap->value;

    // Force a reload of PLS
    prp = actives_prp[get_cpunum()];
    if (prp->debugger && debug_detach_brkpts) {
        debug_detach_brkpts(prp->debugger);
    }
    //RUSH3: If we instead assign "sysmgr_prp", we can probably remove
    //RUSH3: NULL pointer tests in the kernel.S files when they check
    //RUSH3: to see if they have to remove breakpoints from the old
    //RUSH3: process in the ker_exit code.
    actives_prp[get_cpunum()] = 0;

    return EOK;
}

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


void KerextLock(void)
{
#ifndef NDEBUG
    if (!(get_inkernel() & INKERNEL_NOW)) {
        crash();
    }
#endif
    lock_kernel();
}

void KerextUnlock(void)
{
    unlock_kernel();
}


int KerextAmInKernel(void)
{
    return am_inkernel();
}


void KerextStatus(tThread * thp, int status)
{
    if (!thp) {
        thp = get_active_thread(get_cpunum());
    }
    lock_kernel();
    SETKSTATUS(thp, status);
}


int KerextNeedPreempt(void)
{
    return NEED_PREEMPT(get_active_thread(get_cpunum())) ? 1 : 0;
}

int KerextSyncOwner(pid_t pid, int tid)
{
    return SYNC_OWNER_BITS(pid, tid - 1);
}

#include "ksymtab.h"
EXPORT_SYMBOL(KerextLock);
EXPORT_SYMBOL(KerextUnlock);
EXPORT_SYMBOL(KerextAmInKernel);
EXPORT_SYMBOL(KerextStatus);
EXPORT_SYMBOL(KerextNeedPreempt);
EXPORT_SYMBOL(KerextSyncOwner);

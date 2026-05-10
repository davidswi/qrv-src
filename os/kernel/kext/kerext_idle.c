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

void kerext_idle(void *data)
{
    tInterrupt *itp = data;
    tThread *act = get_active_thread(get_cpunum());
    uint64_t tspec;

    timer_next(&tspec);

    if ((itp != NULL) && (itp->handler != NULL) && (get_cpunum() == 0)) {
        tThread *thp;

        thp = itp->thread;
        if (thp->aspace_prp != NULL && thp->aspace_prp != aspaces_prp[get_cpunum()]) {
            /*
             * FIXME: some implementations require the kernel locked
             */
            lock_kernel();
            memmgr.aspace(thp->aspace_prp, &aspaces_prp[get_cpunum()]);
        }
        hook_idle(&tspec, qtimeptr, itp);
    } else {
        halt();
    }

    lock_kernel();
    SETKSTATUS(act, 0);
}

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


static void kerext_process_bind(void *data)
{
    tProcess *prp;
    pid_t pid = *(pid_t *) data;
    tThread *act = get_active_thread(get_cpunum());

    // Verify the target process and thread exists.
    if (pid <= 0) {
        prp = NULL;
    } else if ((prp = lookup_pid(pid)) == NULL) {
        kererr(act, ESRCH);
        return;
    }

    lock_kernel();

#ifndef NDEBUG
    if (prp != NULL) {
        if (act->aspace_prp != NULL)
            crash();
        if (prp->pid != pid)
            crash();
    }
    if (act != get_active_thread(get_cpunum())) {
        crash();
    }

    {
        tProcess *child = act->process;

        if ((child->pid != SYSMGR_PID) && !(child->flags & QRV_FLG_PROC_VFORKED)) {
            crash();
        }
    }
#endif

    // If pid >= 0, we're setting it, otherwise querying
    if (pid >= 0) {
        act->aspace_prp = prp;
    } else {
        prp = act->aspace_prp;
    }

    SETKSTATUS(act, prp ? prp->pid : 0);
}

int ProcessBind(pid_t pid)
{
    return (int)(__Ring0(kerext_process_bind, &pid));
}

#ifdef CONFIG_KERNEL_MODULE_LOADER
#include "ksymtab.h"
EXPORT_SYMBOL(ProcessBind);
#endif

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
#include "procmgr_internal.h"

int procmgr_msg_guardian(resmgr_context_t * ctp, proc_guardian_t * msg)
{
    tProcess *prp, *child;
    pid_t pid;

    if (!(prp = proc_lock_pid(ctp->info.pid))) {
        return EL2HLT;
    }

    pid = prp->guardian ? prp->guardian->pid : 0;

    if (msg->i.pid) {
        if (pid == -1) {
            prp->guardian = 0;
        } else {
            for (child = prp->child; child; child = child->sibling) {
                if (msg->i.pid == child->pid) {
                    prp->guardian = child;
                    break;
                }
            }
            if (!child) {
                return proc_error(ECHILD, prp);
            }
        }
    }

    proc_unlock(prp);

    msg->o.zero1 = 0;
    msg->o.pid = pid;
    SETIOV(ctp->iov + 0, &msg->o, sizeof msg->o);
    return _RESMGR_NPARTS(1);
}

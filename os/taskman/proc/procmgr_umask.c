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

int procmgr_umask(resmgr_context_t * ctp, proc_umask_t * msg)
{
    tProcess *prp;
    unsigned old_umask;

    if (ctp->info.flags & QRV_MI_ENDIAN_DIFF) {
        ENDIAN_SWAP16(&msg->i.subtype);
        ENDIAN_SWAP32(&msg->i.umask);
        ENDIAN_SWAP32(&msg->i.pid);
    }
    switch (msg->i.subtype) {
    case _PROC_UMASK_GET:
    case _PROC_UMASK_SET:
        if (!(prp = proc_lock_pid(msg->i.pid ? msg->i.pid : ctp->info.pid))) {
            return ESRCH;
        }
        old_umask = prp->umask;
        if (msg->i.subtype == _PROC_UMASK_SET) {
            if (msg->i.pid != 0 && !proc_isaccess(prp, &ctp->info)) {
                return proc_error(EPERM, prp);
            }
            prp->umask = msg->i.umask;
        }
        proc_unlock(prp);
        break;
    default:
        return ENOSYS;
    }
    msg->o.zero1 = 0;
    msg->o.umask = old_umask;
    if (ctp->info.flags & QRV_MI_ENDIAN_DIFF) {
        ENDIAN_SWAP32(&msg->o.umask);
    }
    SETIOV(ctp->iov + 0, &msg->o, sizeof msg->o);
    return _RESMGR_NPARTS(1);
}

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

#include <externs.h>
#include "procmgr_internal.h"

int procmgr_fork(resmgr_context_t * ctp, proc_fork_t * msg)
{
    struct loader_context *lcp;
    struct _thread_attr attr;
    tProcess *prp;

    if (!(lcp = procmgr_context_alloc(0, LC_FORK))) {
        return ENOMEM;
    }

    lcp->ctx.flags = msg->i.flags;
    lcp->ctx.ppid = ctp->info.pid;
    lcp->ctx.rcvid = ctp->rcvid;
    memcpy(&lcp->msg, msg, min(sizeof lcp->msg, sizeof *msg));
    /* Signal mask query removed — signals eliminated */
    memset(&lcp->ctx.mask, 0, sizeof(lcp->ctx.mask));

    proc_wlock_adp(sysmgr_prp);
    lcp->ctx.process = ProcessCreate(lcp->ctx.ppid, lcp);
    proc_unlock_adp(sysmgr_prp);
    if (lcp->ctx.process == (void *) -1) {
        procmgr_context_free(lcp);
        return errno;
    }

    if ((prp = proc_lock_pid(lcp->ctx.ppid))) {
        lcp->ctx.process->root = pathmgr_node_clone(prp->root);
        lcp->ctx.process->cwd = pathmgr_node_clone(prp->cwd);

        proc_unlock(prp);
    }

    procmgr_thread_attr(&attr, lcp, ctp);

    if (ThreadCreate(lcp->ctx.process->pid, loader_thread, lcp, &attr) == -1) {
        // Turn terming flag on, we're not doing a thread_destroy
        lcp->ctx.process->flags |= QRV_FLG_PROC_TERMING;
        MsgSendPulse(PROCMGR_COID, attr.sched_param.sched_priority, PROC_CODE_TERM,
                     lcp->ctx.process->pid);
        return ENOMEM;
    }
    return _RESMGR_NOREPLY;
}

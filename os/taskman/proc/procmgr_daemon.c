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

#include <sys/procmgr.h>
#include "externs.h"
#include "procmgr_internal.h"

int procmgr_msg_daemon(resmgr_context_t * ctp, proc_daemon_t * msg)
{
    tProcess *prp;
    int fd;

    if (ctp->info.flags & QRV_MI_ENDIAN_DIFF) {
        ENDIAN_SWAP16(&msg->i.subtype);
        ENDIAN_SWAP32(&msg->i.status);
        ENDIAN_SWAP32(&msg->i.flags);
    }

    if (!(prp = proc_lock_pid(ctp->info.pid))) {
        return ESRCH;
    }
    // First detach from parent returning a status if nessessary
    procmgr_nozombie(prp, msg->i.status);

    // Now detach from session and join proc's session
    // Remember an fd that may need to be closed while not proc_lock()ed
    fd = -1;
    if (prp->flags & QRV_FLG_PROC_SLEADER) {
        prp->pgrp = 1;          // So we don't drop a SIGHUP on ourselves
        fd = procmgr_sleader_detach(prp);
    }
    if (atomic_sub_value(&prp->session->links, 1) == 1) {
        // This should only happen if the session leader died...
        _ksfree(prp->session, sizeof *prp->session);
    }
    prp->session = sysmgr_prp->session;
    atomic_add(&prp->session->links, 1);
    prp->pgrp = prp->pid;

    // Change directory to root
    if (!(msg->i.flags & PROCMGR_DAEMON_NOCHDIR)) {
        if (prp->cwd != prp->root) {
            tNode *old = prp->cwd;

            prp->cwd = pathmgr_node_clone(prp->root);
            pathmgr_node_detach(old);
        }
    }
    // Clear the umask
    if (!(msg->i.flags & PROCMGR_DAEMON_KEEPUMASK)) {
        prp->umask = 0;
    }
    // Return the highest used fd so the lib can close them
    ctp->status = prp->fdcons.nentries;

    // unlock the process;
    proc_unlock(prp);

    // Free up any fd's if nessessary
    if (fd != -1) {
        if (proc_thread_pool_reserve() != 0) {
            return EAGAIN;
        }
        close(fd);
        proc_thread_pool_reserve_done();
    }

    return EOK;
}

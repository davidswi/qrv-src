/*
 * QRV Operating System
 *
 * procmgr_syschan.c — handle system channel registration.
 *
 * When a process starts, crt0 sends a _PROC_SYSCHAN message to taskman
 * with the chid of its system channel.  Taskman looks up the channel
 * and stores the kernel pointer in prp->sys_chp.  This is used by the
 * kernel to deliver pulses (process termination, shutdown, etc.)
 * directly via pulse_deliver().
 *
 * (c) 2020-2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 * SPDX-License-Identifier: Apache-2.0
 */

#include <externs.h>
#include <log.h>

int procmgr_syschan(resmgr_context_t *ctp, proc_syschan_t *msg)
{
    tProcess *prp;
    tChannel *chp;

    prp = proc_lookup_pid(ctp->info.pid);
    if (prp == NULL)
        return ESRCH;

    /* Look up the channel by chid within the requesting process */
    chp = vector_lookup(&prp->chancons, (unsigned)msg->i.chid);
    if (chp == NULL || (chp->type != TYPE_CHANNEL)) {
        LOGF_I("procmgr_syschan: pid %d chid %d not found\n",
               prp->pid, msg->i.chid);
        return EBADF;
    }

    prp->sys_chp = chp;

    LOGF_T("procmgr_syschan: pid %d registered system channel (chid=%d)\n",
           prp->pid, msg->i.chid);

    /* Reply with success */
    msg->o.zero = EOK;
    MsgReply(ctp->rcvid, EOK, &msg->o, sizeof(msg->o));
    return _RESMGR_NOREPLY;
}

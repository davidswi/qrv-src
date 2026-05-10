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



tProcess *rdecl lookup_pid(pid_t pid)
{
    tProcess *prp;
    unsigned id;

    if ((id = PINDEX(pid)) < process_vector.nentries &&
        VECP(prp, &process_vector, id) && prp->pid == pid) {
        return (prp);
    }

    return (NULL);
}


tConnect *rdecl lookup_connect(unsigned coid)
{
    tVector *vec;
    tConnect *cop;

    vec = &get_active_thread(get_cpunum())->process->fdcons;
    if (coid & QRV_SIDE_CHANNEL) {
        coid &= ~QRV_SIDE_CHANNEL;
        vec = &get_active_thread(get_cpunum())->process->chancons;
    }

    /* 'coid' is unsigned so comparison with nentries is straightforward */
    if (vec && (unsigned) coid < vec->nentries && VECAND(cop = VEC(vec, coid), 1) == 0) {
        return (VECAND(cop, ~3));
    }

    return (NULL);
}


//
// This routine looks up a connection and then selects a thread from one
//
tConnect *rdecl lookup_rcvid(tKerArgs * kap, int rcvid, tThread ** thpp)
{
    tConnect *cop;
    tThread *thp, *act = get_active_thread(get_cpunum());
    unsigned tid;

    if ((cop = vector_lookup(&act->process->chancons, MCINDEX(rcvid))) == NULL
        || (cop->type != TYPE_CONNECTION)
        || (cop->process == NULL)) {
        kererr(act, ESRCH);
        return (NULL);
    }

    tid = MTINDEX(rcvid);
    if (cop->flags & COF_NETCON) {
        if (cop->un.net.cred == NULL) {
            kererr(act, EBADF);
            return (NULL);
        }
        if (act->process == net.prp
            && (cop->scoid != MCINDEX(rcvid) || cop->channel->process != net.prp)) {
            thp = cop->channel ? vector_lookup(&cop->channel->process->threads, tid) : NULL;
        } else {
            thp = vector_lookup(&vthread_vector, tid);
            if (kap) {
                *thpp = thp;
                return (net_send2(kap, tid, cop, thp));
            }
        }
    } else {
        thp = vector_lookup(&cop->process->threads, tid);
    }

    if (thp == NULL) {
        if (kap && (KTYPE(act) == __KER_MSG_DELIVER_EVENT || KTYPE(act) == __KER_MSG_VERIFY_EVENT)) {
            // If the event is to be delivered to a process and the initial
            // thread if the rcvid doesn't exist, use the valid thread.
            switch (SIGEV_GET_TYPE(kap->msg_deliver_event.event)) {
            case SIGEV_SIGNAL_THREAD:
            case SIGEV_UNBLOCK:
            case SIGEV_INTR:
                break;

            default:
                thp = cop->process->valid_thp;
            }
        }

        if (thp == NULL) {
            kererr(act, ESRCH);
            return (NULL);
        }
    }

    *thpp = thp;
    return (cop);
}


tLimits *rdecl lookup_limits(uid_t uid)
{
    tLimits *lip;

    for (lip = limits_list; lip; lip = lip->next) {
        if (lip->uid == uid) {
            break;
        }
    }

    return (lip);
}

#ifdef CONFIG_KERNEL_MODULE_LOADER
#include "ksymtab.h"
EXPORT_SYMBOL(lookup_pid);
EXPORT_SYMBOL(lookup_rcvid);
#endif

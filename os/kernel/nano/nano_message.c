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
#include <unistd.h>

/**
 * \brief TODO
 */
uint32_t rdecl keygen(iov_t * msg, int32_t parts, uint32_t key1)
{
    uint32_t key2;
    int32_t i;
    char *cp, *cpend;

    key2 = 0;
    for (i = 0; i < parts; ++i) {
        cp = msg[i].iov_base;
        for (cpend = cp + msg[i].iov_len; cp < cpend; ++cp) {
            key2 = ((key2 << 1) ^ key1) + *cp;
        }
    }

    return (key2);
}


/**
 * \brief TODO
 */
void rdecl get_rcvinfo(tThread * thp, int tid, tConnect * cop, struct _msg_info *rep)
{
    tProcess *prp;

#ifndef NDEBUG
    if (thp == NULL)
        crash();
#endif

    // thp->process == cop->process if we used net_send2()
    if ((cop->flags & COF_NETCON) && TYPE_MASK(thp->type) == TYPE_VTHREAD) {
        rep->srcnd = thp->un.net.srcnd;
        rep->nd = cop->un.net.nd;
        rep->pid = cop->un.net.pid;
        if ((rep->flags = (cop->un.net.flags & QRV_MI_ENDIAN_BIG))) {
            /* Remote is big-endian, we are little-endian */
            rep->flags |= QRV_MI_ENDIAN_DIFF;
        }
    } else {
        rep->srcnd = cop->un.lcl.nd;
        rep->nd = ND_LOCAL_NODE;
        rep->pid = cop->process->pid;
        rep->flags = 0;
    }
    rep->chid = cop->channel ? cop->channel->chid : -1;
    rep->scoid = cop->scoid | QRV_SIDE_CHANNEL;
    rep->msglen = thp->args.ms.msglen;
    rep->srcmsglen = (thp->flags & QRV_FLG_THR_BUFF_MSG) ?
        thp->args.ms.msglen : thp->args.ms.srcmsglen;
    rep->dstmsglen = thp->args.ms.dstmsglen;
    rep->coid = (_Int32t)thp->args.ms.coid;
    rep->priority = thp->priority;
    if (tid == -1) {
        tid = (int)thp->tid;
    }
    rep->tid = tid + 1;

    // Is there an unblock pending on the thread?
    if (thp->flags & QRV_FLG_THR_UNBLOCK_REQ) {
        rep->flags |= QRV_MI_UNBLOCK_REQ;
    }
    // In the case of Net doing an info request we let him know
    // if the process credentials have changed.
    if (TYPE_MASK(thp->type) == TYPE_THREAD) {
        prp = thp->process;

        if (get_active_thread(get_cpunum())->process == net.prp &&
            rep->chid == net.chp->chid && (cop->flags & COF_NETCON) == 0) {
            if (cop->flags & COF_VCONNECT) {
                cop = cop->un.lcl.cop;
            }
            if (prp->seq != cop->un.lcl.seq) {
                cop->un.lcl.seq = prp->seq;
                rep->flags |= QRV_MI_NET_CRED_DIRTY;
            }
            rep->msglen = thp->key;
        }
    }
}



int viov_to_piov(tProcess * prp, iov_t * piop, int pparts, iov_t * viop, int vparts, int voffset)
{
    char *vaddr;
    paddr_t paddr;
    size_t vlen, n;
    int nparts;

    // Skip over the offset specified in the virtual iov.
    while ((voffset -= (int)GETIOVLEN(viop)) >= 0) {
        ++viop;
        if (--vparts == 0) {
            return 0;
        }
    }
    // Set vaddr and vlen to point within the current viop entry.
    // voffset is negative here: negate to get unsigned byte count
    vlen = (size_t)(-voffset);
    vaddr = (GETIOVLEN(viop) - vlen) + (char *) GETIOVBASE(viop);

    // Step through each virtual part producing one or more physical parts.
    for (nparts = 0; pparts;) {

        for (; pparts && vlen; vlen -= n, vaddr += n) {

            // Limit steps to 1 page.
            n = min(vlen, memmgr.pagesize);

            // Convert virtual addr to physical addr.
            if (memmgr.vaddrinfo(prp, (uintptr_t) vaddr, &paddr, NULL, VI_NORMAL) == PROT_NONE) {
                paddr = ~(paddr_t) 0;
            }
            // Check if address is contiguous.
            if (nparts
                && paddr == (paddr_t) (uintptr_t) GETIOVBASE(piop - 1) + GETIOVLEN(piop - 1)) {
                SETIOV(piop - 1, GETIOVBASE(piop - 1), GETIOVLEN(piop - 1) + n);
                continue;
            }
            // Page not contiguous in physical memory so create new part.
            SETIOV(piop, (intptr_t) paddr, n);
            ++piop;
            --pparts;
            ++nparts;
        }

        // Finished current virtual part. Any more parts?
        if (--vparts == 0) {
            break;
        }
        // Move to next virtual part.
        ++viop;
        vaddr = GETIOVBASE(viop);
        vlen = GETIOVLEN(viop);
    }

    return nparts;
}


/**
 * \brief TODO
 *
 * \note The server ends up reply blocked on the network thread who will
 *        msgreadv/msgreadiov/msgwritev the data in/out.
 */
tConnect *rdecl net_send2(tKerArgs * kap, unsigned vtid, tConnect * cop, tThread * thp)
{
    tThread *act = get_active_thread(get_cpunum());
    int type = (int)KTYPE(act);
    int status;
    unsigned prio;

    if (!net.chp) {
        // qnet is either dead or never started. For dead case, have to repair vthreads
        if (type == __KER_CHANNEL_DESTROY) {
            if (thp->args.ms.server != 0) {
                thp->args.ms.server->client = 0;
                thp->args.ms.server = 0;
            }
            switch (thp->state) {
            case STATE_SEND:
            case STATE_NET_SEND:
                // Remove vthread from send queue
                pril_rem(&cop->channel->send_queue, thp);
                break;
            default:
                // Remove vthread from reply queue
                LINKPRIL_REM(thp);
                break;
            }
            thp->state = STATE_STOPPED;
            snap_time(&thp->timestamp_last_block, 0);

            _TRACE_TH_EMIT_STATE(thp, STOPPED);
        }
        kererr(act, ENOREMOTE);
        return NULL;
    }

    switch (type) {
    case __KER_MSG_VERIFY_EVENT:
        // @@@ Not supported yet
        kererr(act, ENOREMOTE);
        return NULL;

    case __KER_MSG_DELIVER_EVENT:
    case __KER_CHANNEL_DESTROY:
        // These are the only two that don't need a reply blocked connection
        break;

    default:
        if (thp->state != STATE_REPLY || thp->blocked_on != cop) {
            kererr(act, ESRCH);
            return NULL;
        }
    }

    act->args.ms.rparts = 0;

    switch (type) {
    case __KER_MSG_READV:
        act->args.ms.srcmsglen = (uint32_t)xferlen(act, kap->msg_readv.rmsg, kap->msg_readv.rparts);
        act->args.ms.rmsg = kap->msg_readv.rmsg;
        act->args.ms.rparts = kap->msg_readv.rparts;
        act->args.ms.sparts = 0;
        act->args.ms.msglen = kap->msg_readv.offset;
        break;

    case __KER_MSG_READWRITEV:
        kererr(act, ENOREMOTE);
        return NULL;

    case __KER_MSG_WRITEV:
        act->args.ms.srcmsglen = (uint32_t)xferlen(act, kap->msg_writev.smsg, kap->msg_writev.sparts);
        act->args.ms.smsg = kap->msg_writev.smsg;
        act->args.ms.sparts = kap->msg_writev.sparts;
        act->args.ms.msglen = kap->msg_writev.offset;
        break;

    case __KER_MSG_REPLYV:
        act->args.ms.srcmsglen = (uint32_t)xferlen(act, kap->msg_replyv.smsg, kap->msg_replyv.sparts);
        act->args.ms.smsg = kap->msg_replyv.smsg;
        act->args.ms.sparts = kap->msg_replyv.sparts;
        act->args.ms.msglen = (uint32_t)kap->msg_replyv.status;
        break;

    case __KER_MSG_DELIVER_EVENT:
        act->args.msbuff.msglen = sizeof *kap->msg_deliver_event.event;
        memcpy(act->args.msbuff.buff, kap->msg_deliver_event.event,
               sizeof *kap->msg_deliver_event.event);
        lock_kernel();
        act->flags |= QRV_FLG_THR_BUFF_MSG;
        break;

    case __KER_CHANNEL_DESTROY:
        act->args.msbuff.msglen = sizeof(int);
        *(int *) act->args.msbuff.buff = ESRCH;
        lock_kernel();
        act->flags |= QRV_FLG_THR_BUFF_MSG;
        type = __KER_MSG_ERROR;
        break;

    case __KER_MSG_ERROR:
        act->args.msbuff.msglen = sizeof kap->msg_error.err;
        memcpy(act->args.msbuff.buff, &kap->msg_error.err, sizeof kap->msg_error.err);
        lock_kernel();
        act->flags |= QRV_FLG_THR_BUFF_MSG;
        break;

    case __KER_MSG_CURRENT:
        return cop;

    default:
        crash();
    }

    lock_kernel();

    if (type == __KER_MSG_REPLYV || type == __KER_MSG_ERROR) {
        if (thp->args.ms.server != 0) {
            thp->args.ms.server->client = 0;
            thp->args.ms.server = 0;
        }
        switch (thp->state) {
        case STATE_SEND:
        case STATE_NET_SEND:
            // Remove vthread from send queue
            pril_rem(&cop->channel->send_queue, thp);
            break;
        default:
            // Remove vthread from reply queue
            LINKPRIL_REM(thp);
            break;
        }
        thp->state = STATE_STOPPED;

        _TRACE_TH_EMIT_STATE(thp, STOPPED);
    } else {
        ++cop->links;       // Since qnet's reply will decrement it
    }

    /* this is not a client blocked for server, no onbehalf */
    act->args.ms.server = 0;
    act->args.ms.coid = vtid;
    act->state = STATE_REPLY;
    act->restart = 0;

    _TRACE_TH_EMIT_STATE(act, REPLY);
    block();
    act->blocked_on = cop;
    LINKPRIL_BEG(net.chp->reply_queue, act, tThread);

    prio = act->priority;
    if (prio > NUM_PRI - 1)
        prio = NUM_PRI - 1;
    if ((status = pulse_deliver(net.chp, prio | _PULSE_PRIO_VTID,
                                type, (act->tid << 16) | (cop->un.net.coid & 0xffff),
                                (intptr_t) act, 0)) != EOK) {
        force_ready(act, (unsigned)status | _FORCE_SET_ERROR);
    }

    return NULL;
}


tVthread *rdecl net_send1(unsigned vtid, struct _vtid_info *vtp)
{
    tVthread *thp;
    unsigned prio;

    thp = vector_lookup(&vthread_vector, vtid);
#ifndef NDEBUG
    if (thp == NULL || thp->un.net.vtid != vtid)
        crash();
#endif

    thp->args.ms.coid = vtp->coid;
    prio = vtp->priority;
    if (prio > NUM_PRI - 1)
        prio = NUM_PRI - 1;
    thp->priority = (uint8_t)prio;
    thp->key = (uint32_t)vtp->keydata; /* opaque 32-bit key from network */
    thp->un.net.srcnd = vtp->srcnd;

    return thp;
}


void rdecl remove_unblock(tThread * thp, tConnect * cop, int rcvid)
{
    tPulse *pup, *pup2;
    tChannel *chp = cop->channel;

    if (chp == NULL) {
        return;
    }

    for (pup = pril_first(&chp->send_queue); pup; pup = pup2) {
        pup2 = pril_next(pup);
        if ((TYPE_MASK(pup->type) == TYPE_PULSE)
            && (pup->code == _PULSE_CODE_UNBLOCK)
            && (pup->value == rcvid)) {
            lock_kernel();
            pril_rem(&chp->send_queue, pup);
            object_free(chp->process, &pulse_souls, pup);
        }
    }

    thp->internal_flags &= ~QRV_ITF_UNBLOCK_QUEUED;
}

int rdecl net_sendmsg(tThread * act, tConnect * cop, unsigned prio)
{
    tChannel *chp;
    tThread *thp;

    // Get dst channel.
    if ((chp = cop->channel) == NULL) {
        return EBADF;
    }

    act->args.msbuff.rmsg = (void *) -1;
    act->args.msbuff.rparts = 0;

    lock_kernel();
    act->flags |= QRV_FLG_THR_BUFF_MSG;

    thp = chp->receive_queue;
#if CONFIG_PROCESSORS_MAX > 1 && defined(CONFIG_SMP_MSGOPT)
    while ((thp != NULL) && (thp->internal_flags & QRV_ITF_MSG_DELIVERY)) {
        thp = thp->next.thread;
    }
#endif
    if ((thp != NULL) && !(thp->internal_flags & QRV_ITF_RCVPULSE)) {
        thp->flags |= QRV_FLG_THR_SHORT_MSG;
        thp->blocked_on = act;
        // Indicate that there is a receiver depending on data in our tThread object.
        act->internal_flags |= QRV_ITF_SPECRET_PENDING;

        SETKSTATUS(thp, -((act->tid << 16) | cop->scoid));

        thp->restart = NULL;
        if (thp->args.ri.info) {
            thp->args.ri.cop = cop;
            thp->args.ri.thp = act;
            thp->flags |= QRV_FLG_THR_RCVINFO;
        }
        // Unlink receive thread from the receive queue.
        LINKPRIL_REM(thp);

        // By default the receiver runs with message driven priority.
        if ((chp->flags & QRV_FLG_CHF_FIXED_PRIORITY) == 0) {
            thp->real_priority = thp->priority = (uint8_t)prio;
        }

        /* this is not a client blocked for server, no onbehalf */
        act->args.ms.server = 0;

        // Block the active thread and ready the receiver thread
        act->state = STATE_NET_REPLY;   // Must be set before calling block_and_ready()

        _TRACE_TH_EMIT_STATE(act, NET_REPLY);
        block_and_ready(thp);
        act->blocked_on = cop;

        // Link the now reply blocked sending thread in the reply queue
        LINKPRIL_BEG(chp->reply_queue, act, tThread);
        ++cop->links;

        return ENOERROR;
    }

    if (chp->process->flags & (QRV_FLG_PROC_TERMING | QRV_FLG_PROC_ZOMBIE | QRV_FLG_PROC_COREDUMP)) {
        return ENXIO;
    }
    act->state = STATE_NET_SEND;    // Must be set before calling block()
    _TRACE_TH_EMIT_STATE(act, NET_SEND);
    block();
    act->blocked_on = cop;
    pril_add(&chp->send_queue, act);
    ++cop->links;

    // To prevent priority inversion, boost all threads in the server
    if ((chp->flags & QRV_FLG_CHF_FIXED_PRIORITY) == 0) {
        unsigned i;

        for (i = 0; i < chp->process->threads.nentries; ++i) {
            if (VECP(thp, &chp->process->threads, i) && thp->priority < prio
                && thp->last_chid == chp->chid) {
                adjust_priority(thp, prio, thp->dpp, 1);
                thp->real_priority = thp->priority;
            }
        }
    }

    return ENOERROR;
}

int rdecl net_send_pulse(tThread * act, tConnect * cop, unsigned coid, unsigned prio, int code, int value)
{
    struct _pulse *p;

    prio = 0xff & prio;
    if (prio == 0 || prio > NUM_PRI - 1) {
        return EINVAL;
    }
    act->args.msbuff.coid = coid;
    act->args.msbuff.msglen = sizeof(int) + sizeof(struct _pulse);
    act->args.msbuff.dstmsglen = __KER_MSG_SEND_PULSE;
    *(unsigned *) (&act->args.msbuff.buff[0]) = prio;
    p = (struct _pulse *) &act->args.msbuff.buff[sizeof(int)];
    p->type = _PULSE_TYPE;
    p->subtype = _PULSE_SUBTYPE;
    p->code = (_Int8t)code;
    p->value.sival_int = value;
    p->scoid = cop->scoid;

    return net_sendmsg(act, cop, prio);
}

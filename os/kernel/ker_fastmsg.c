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

#include <unistd.h>
#include <sys/slogcodes.h>
#include "externs.h"

/*
 * New message passing code.
 * Faster version than original -- optimizes for the common resmgr cases:
 * - process to process msgpass
 * - small messages (less than 128-256 bytes) or...
 * - larger messages with multi-iov_t
 * - normally, offsets into copy routine are zero
 * - msginfo is requested
 * - we rarely get send-blocked
 * - send and reply length are requested
 *
 * It improves performance by doing the following
 * For short messaged:
 * - dramatically increases the range of messages handled through the
 *   short message path (from 32 up to about 256 bytes)
 * - allows the handling of multi-iov_t short messages
 * - the 2 changes above typically allow handling of 95%+ of send and
 *   80%+ of replies in the fast path (it was less than 50% with old code)
 * Large messages are improved as follows:
 * - make a copy of the incoming IOVs before blocking (up to a max)
 * - the fast copy routine now integrates the aspace map and copy in one
 * - we branch off early after checking that we meet conditions above
 *
 * We also remove the specret processing if possible. This leads to
 * some simplifications, and also solves some of the issues with the non-atomicity of
 * the message xfer code in the kernel (a reply to a thread sneaking in between
 * the receive and specret path, for example)
 *
 *
 */

/*
 * memcpy routines inlined — arch-specific override via kercpu.h
 */

#ifndef __inline_xfer_memcpy
#define __inline_xfer_memcpy(a,b,c) memcpy(a,b,c)
#endif

#ifndef NO_INLINE_BLOCKANDREADY
#	if CONFIG_PROCESSORS_MAX <= 1
#		define INLINE_BLOCKANDREADY
#	endif
#endif

/* Fast path rcvinfo stuffing for the local case with no pending unblock */

#define RCVINFO_ENDIAN_FLAG		(0)

#define STUFF_RCVINFO(thp, cop, info) 						\
	{															\
		struct _msg_info *rep = (info);							\
																\
		if((cop->flags & COF_NETCON && TYPE_MASK(thp->type) == TYPE_VTHREAD) || \
		   (thp->process == net.prp &&                      	\
		   (cop)->channel->chid == net.chp->chid &&             \
		   ((cop)->flags & COF_NETCON) == 0)) {                 \
			get_rcvinfo(thp, -1, cop, info);					\
		} else {												\
			rep->nd = ND_LOCAL_NODE;							\
			rep->srcnd = (cop)->un.lcl.nd;						\
			rep->pid = (cop)->process->pid;						\
			rep->tid = (_Int32t)((thp)->tid + 1);				\
			rep->chid = (cop)->channel->chid;					\
			rep->scoid = (cop)->scoid | QRV_SIDE_CHANNEL;		\
			rep->coid = (_Int32t)(thp)->args.ms.coid;			\
			rep->msglen = (thp)->args.ms.msglen;				\
			rep->srcmsglen = ((thp)->flags & QRV_FLG_THR_BUFF_MSG) ?	\
				(thp)->args.ms.msglen :							\
				(thp)->args.ms.srcmsglen;						\
			rep->dstmsglen = (thp)->args.ms.dstmsglen;			\
			rep->priority = (thp)->priority;					\
			rep->flags = RCVINFO_ENDIAN_FLAG;					\
		}														\
	}


#if CONFIG_PROCESSORS_MAX > 1 && defined(CONFIG_SMP_MSGOPT)
#define		START_SMP_XFER(thp1, thp2)							\
	{															\
			*(volatile void**) &((thp1)->blocked_on) = (thp2);							\
			*(volatile int_fl_t*) &((thp1)->internal_flags) |= QRV_ITF_MSG_DELIVERY;	\
			*(volatile int_fl_t*) &((thp2)->internal_flags) |= QRV_ITF_MSG_DELIVERY;	\
	}

#define		END_SMP_XFER(thp1, thp2)							\
	{															\
			*(volatile int_fl_t*) &((thp2)->internal_flags) &= ~QRV_ITF_MSG_DELIVERY;	\
			*(volatile int_fl_t*) &((thp1)->internal_flags) &= ~QRV_ITF_MSG_DELIVERY;	\
			*(volatile void**) &((thp1)->blocked_on) = (0);								\
	}

#else
#define 	START_SMP_XFER(act, thp)
#define 	END_SMP_XFER(act, thp)
#endif

/*
 * Handle CPU memmgr.aspace implementations that need the kernel locked
 */
#define	SWITCH_ASPACE(aspace_prp, aspacep, act)		\
	memmgr.aspace(aspace_prp, aspacep)

static
#if defined(__GNUC__) || defined(__INTEL_COMPILER)
 __inline__
#endif
 tConnect * rdecl inline_lookup_connect(tProcess * prp, unsigned coid)
{
    tVector *vec;
    tConnect *cop;

    if (coid & QRV_SIDE_CHANNEL) {
        coid &= ~QRV_SIDE_CHANNEL;
        vec = &prp->chancons;
    } else {
        vec = &prp->fdcons;
    }

    /* Do unsigned compare with 'coid' to catch negative values as well */
    if (vec && coid < vec->nentries && VECAND(cop = VEC(vec, coid), 1) == 0) {
        return (VECAND(cop, ~3));
    }

    return (NULL);
}

int kdecl ker_msg_sendv(tThread * act, struct kerargs_msg_sendv *kap)
{
    tConnect *cop;
    tChannel *chp;
    int type = (int)KTYPE(act);
    tThread *thp;
    tThread *sender;
    tProcess *actprp = act->process;
    unsigned th_flags = 0;
    uint32_t net_srcmsglen = -1U;


    /*
     * These are the usual incoming checks
     *  - validate connection
     *  - get channel pointer
     *  - check for cancellation
     */

    // Lookup src connect.
    if ((cop = inline_lookup_connect(actprp, kap->coid)) == NULL || cop->type != TYPE_CONNECTION) {
        DBGOUT("ker_msg_sendv: coid=0x%x lookup FAILED (cop=%p type=%d)\n",
               kap->coid, (void *)cop, cop ? cop->type : -1);
        return EBADF;
    }
    // Get dst channel.
    if ((chp = cop->channel) == NULL) {
        DBGOUT("ker_msg_sendv: cop=%p channel is NULL\n", (void *)cop);
        return EBADF;
    }

    _TRACE_COMM_EMIT_SMSG(act, cop, (act->tid << 16) | cop->scoid);

    if (PENDCAN(TLS_FLAGS_SAFE(act)) && (type != __KER_MSG_SENDVNC)) {
        lock_kernel();
        SETKIP_FUNC(act, act->process->canstub);
        return ENOERROR;
    }

    /*
     * The base conditions are now met. If this is a netcon or async channel,
     * we handle separately
     */
    if (chp->flags & (QRV_FLG_CHF_ASYNC | QRV_FLG_CHF_GLOBAL)) {
        /* Async/global channels not supported in QRV-OS */
        return ENOSYS;
    }

    sender = act;

    // Store incoming args
    if (cop->flags & COF_NETCON) {
        RD_PROBE_INT(act, kap->rmsg, sizeof(struct _vtid_info) / sizeof(int));
        sender =
            (tThread *) (void *) net_send1((unsigned)kap->rparts, (struct _vtid_info *) (void *) kap->rmsg);
        if (sender == NULL) {
            return EINVAL;
        }
        if (sender->state != STATE_STOPPED)
            crash();
        sender->args.ms.rmsg = kap->rmsg;
        sender->args.ms.rparts = kap->rparts;
        act->args.ms.smsg = kap->smsg;
        act->args.ms.sparts = kap->sparts;
        // Do this up-front while we have addressabilty
        net_srcmsglen = (uint32_t)((struct _vtid_info *) (void *) kap->rmsg)->srcmsglen;
    } else {
        sender->args.ms.coid = (uint32_t)kap->coid;
        sender->args.ms.rmsg = kap->rmsg;
        sender->args.ms.rparts = kap->rparts;
    }

    sender->flags &= ~QRV_FLG_THR_BUFF_MSG;
    // Make sure the SPECRET_PENDING bit isn't set when we don't need it.
    sender->internal_flags &= ~QRV_ITF_SPECRET_PENDING;

    // Validate incoming IOVs - override for QNET case - rparts/rmsg have special meaning
    if (cop->flags & COF_NETCON) {
        sender->args.ms.dstmsglen = (uint32_t)((struct _vtid_info *) (void *) kap->rmsg)->dstmsglen;
    } else if (kap->rparts >= 0) {
        size_t len = 0;
        size_t len_last = 0;
        iov_t *iov = kap->rmsg;
        int rparts = kap->rparts;
        int niov = 0;

        // Incoming reply iov_t -- make copy of reply IOVs
        // Calculate reply length -- even if not requested, it is almost free
        // Also do boundary check
        while (rparts) {
            uintptr_t base, last;

            len += GETIOVLEN(iov);
            if (len < len_last) {
                /*overflow. excessively long user iov_t, possibly overlayed. pr62575 */
                return EOVERFLOW;
            }
            len_last = len;
            base = (uintptr_t) GETIOVBASE(iov);
            last = base + GETIOVLEN(iov) - 1;
            if (((base > last) || !WITHIN_BOUNDARY(base, last, sender->process->boundary_addr))
                && (GETIOVLEN(iov) != 0)) {
                return EFAULT;
            }
            // Keep copy of iov_t
            if (niov < _NUM_CACHED_REPLY_IOV) {
                //  sender->args.ms.riov[niov] = *iov;
            }
            ++iov;
            ++niov;
            --rparts;
        }
        sender->args.ms.dstmsglen = (uint32_t)len;
    } else {
        // Single part -- validate and store reply address
        uintptr_t base, last;
        base = (uintptr_t) kap->rmsg;
        last = base + (unsigned)(-kap->rparts) - 1;
        if ((base > last) || !WITHIN_BOUNDARY(base, last, sender->process->boundary_addr)) {
            // We know length is non-zero from test above
            return EFAULT;
        }
        sender->args.ms.dstmsglen = (uint32_t)(-kap->rparts);
    }


    /* Send IOVs */
    if (kap->sparts < 0) {
        // Single part -- do the boundary check and copy if short message
        uintptr_t base, last;
        int len;

        base = (uintptr_t) kap->smsg;
        len = -kap->sparts;
        last = base + (unsigned)len - 1;
        if ((base > last) || !WITHIN_BOUNDARY(base, last, sender->process->boundary_addr)) {
            // We know length is non-zero from test above
            return EFAULT;
        }
        sender->args.ms.srcmsglen = (uint32_t)len;

        if (len <= sizeof(sender->args.msbuff.buff)) {
            (void) __inline_xfer_memcpy(sender->args.msbuff.buff, (char *) base,
                                        sender->args.msbuff.msglen = (uint32_t)len);
            th_flags = QRV_FLG_THR_BUFF_MSG;
        }
    } else if (kap->sparts == 1) {
        // Single iov_t -- do the boundary check and copy if short message
        uintptr_t base, last, len;

        base = (uintptr_t) GETIOVBASE(kap->smsg);
        len = GETIOVLEN(kap->smsg);
        last = base + len - 1;
        if (((base > last) || !WITHIN_BOUNDARY(base, last, sender->process->boundary_addr))
            && (len != 0)) {
            return EFAULT;
        }
        sender->args.ms.srcmsglen = (uint32_t)len;
        if (len <= sizeof(sender->args.msbuff.buff)) {
            (void) __inline_xfer_memcpy(sender->args.msbuff.buff, (char *) base,
                                        sender->args.ms.msglen = (uint32_t)len);
            th_flags = QRV_FLG_THR_BUFF_MSG;
        }
    } else {
        // Multi iov_t case
        size_t len = 0;
        size_t len_last = 0;
        iov_t *iov = kap->smsg;
        int sparts = kap->sparts;

        // Calculate send length -- even if not requested, it is almost free
        // Also do boundary check
        while (sparts) {
            uintptr_t base, last;

            len += GETIOVLEN(iov);
            if (len < len_last) {
                /*overflow. excessively long user iov_t, possibly overlayed. pr62575 */
                return EOVERFLOW;
            }
            len_last = len;
            base = (uintptr_t) GETIOVBASE(iov);
            last = base + GETIOVLEN(iov) - 1;
            if (((base > last) || !WITHIN_BOUNDARY(base, last, sender->process->boundary_addr))
                && (GETIOVLEN(iov) != 0)) {
                return EFAULT;
            }
            ++iov;
            --sparts;
            // TODO: cache iov_t copy for deferred send (only needed if no receiver)
            //if(niov < _NUM_CACHED_SEND_IOV) {
            //  sender->args.ms.siov[niov] = *iov;
            //}
        }
        sender->args.ms.srcmsglen = (uint32_t)len;
        if (len <= sizeof(sender->args.msbuff.buff)) {
            size_t pos = 0;
            iov = kap->smsg;
            sparts = kap->sparts;
            // Multi-iov_t incoming message that is short
            // FIXME -- need memcpy_siov for efficiency
            while (sparts) {
                size_t ilen = GETIOVLEN(iov);
                __inline_xfer_memcpy(&sender->args.msbuff.buff[pos], GETIOVBASE(iov), ilen);

                pos += ilen;
                iov++;
                sparts--;
            }
            sender->args.ms.msglen = (uint32_t)len;
            th_flags = QRV_FLG_THR_BUFF_MSG;
        }
    }

    // Now that the up-front business is done, we do the actual copy. If
    // this was identified as a short message, we have copied the message into the msgbuff area.

    // Was there was a waiting thread on the channel?

    thp = chp->receive_queue;
#if CONFIG_PROCESSORS_MAX > 1 && defined(CONFIG_SMP_MSGOPT)
    while ((thp != NULL) && (thp->internal_flags & QRV_ITF_MSG_DELIVERY)) {
        thp = thp->next.thread;
    }
#endif
    if ((thp != NULL) && !(thp->internal_flags & QRV_ITF_RCVPULSE)) {

        int xferstat;
        // If an immediate timeout was specified we return immediately.
        if (IMTO(act, STATE_REPLY)) {
            sender->flags &= ~QRV_FLG_THR_BUFF_MSG;
            return ETIMEDOUT;
        }
        // Is this a long message?
        if (th_flags == 0) {
            sender->args.ms.smsg = kap->smsg;
            sender->args.ms.sparts = kap->sparts;
            START_SMP_XFER(act, thp);
            // Yes. Transfer the data.
            xferstat = xfermsg(thp, act, 0, 0);
            sender->args.ms.msglen = act->args.ms.msglen;

            lock_kernel();
            END_SMP_XFER(act, thp);

#if CONFIG_PROCESSORS_MAX > 1 && defined(CONFIG_SMP_MSGOPT)
            if (thp->internal_flags & QRV_ITF_MSG_FORCE_RDY) {
                force_ready(thp, KSTATUS(thp));
                thp->internal_flags &= ~QRV_ITF_MSG_FORCE_RDY;
                KERCALL_RESTART(act);
                act->restart = 0;
                return ENOERROR;
            }
            if (act->flags & (QRV_FLG_THR_SIG_ACTIVE | QRV_FLG_THR_CANCELSELF)) {
                /* send is a cancelation point */
                KERCALL_RESTART(act);
                act->restart = 0;
                return ENOERROR;
            }
#endif

            if (xferstat) {
                lock_kernel();
                // If sender faulted let him know and abort the operation
                // without waking up the receiver.
                if (xferstat & XFER_SRC_FAULT) {
                    goto send_fault;
                }
                // If receiver faulted, wake him up with an error and fail the
                // send.
                goto rcv_fault;
            }
        } else {

            // Short message. We do the following:
            // - switch aspace to receiver
            if (thp->aspace_prp && thp->aspace_prp != aspaces_prp[get_cpunum()]) {
                /*
                 * Lock/unlock kernel if necessary before calling memmgr.aspace
                 */
                SWITCH_ASPACE(thp->aspace_prp, &aspaces_prp[get_cpunum()], act);
            }
            // - copy message and handle errors
            if ((xferstat =
                 xfer_cpy_diov(thp, thp->args.ri.rmsg, sender->args.msbuff.buff,
                               thp->args.ri.rparts, sender->args.msbuff.msglen))) {
                lock_kernel();
                // Has to be a receiver fault;
                goto rcv_fault;
            }
            sender->flags |= QRV_FLG_THR_BUFF_MSG;
            // Note: below this point, we should NOT reference kap anywhere
            // as kap points to the original aspace
        }


        // If the receive specified an info buffer stuff it as well.
        // However, we are not in the address space of the destination
        // thread, we switch now
        thp->restart = NULL;

        if (thp->args.ri.info) {
            struct _msg_info *repp = thp->args.ri.info;
            // Fill in rcvinfo
            // Switch to aspace of receiver. It's already adjusted if short msg.
            if (th_flags == 0) {
                if (thp->aspace_prp && thp->aspace_prp != aspaces_prp[get_cpunum()]) {
                    /*
                     * Kernel is already locked so we don't need SWITCH_ASPACE
                     */
                    memmgr.aspace(thp->aspace_prp, &aspaces_prp[get_cpunum()]);
                }
                if (cop->flags & COF_NETCON) {
                    // Note: have to adjust srcmsglen before stuffing rcvinfo!
                    sender->args.ms.srcmsglen = net_srcmsglen;
                }
            }
            // We can use a fast inline version as we know the thread does not
            // have an unblock pending
            STUFF_RCVINFO(sender, cop, thp->args.ri.info);

            // RUSH: Adjust msglen in better fashion...
            if (thp->args.ms.srcmsglen < repp->msglen) {
                repp->msglen = thp->args.ms.srcmsglen;
            }
        }

        lock_kernel();
        SETKSTATUS(thp, (sender->tid << 16) | cop->scoid);

        // Unlink receive thread from the receive queue.
        LINKPRIL_REM(thp);

        sender->args.ms.server = thp;
        thp->client = sender;

        // Check fast path conditions - no timeouts, no QNET, no sporadic.
        // We can inline the block_and_ready()
        if ((sender->timeout_flags == 0) &&
            (thp->timeout_flags == 0) &&
            !(cop->flags & COF_NETCON) &&
            !(chp->flags & QRV_FLG_CHF_FIXED_PRIORITY) && !IS_SCHED_SS(sender)) {

            // By default the receiver runs with message driven priority.
            thp->real_priority = thp->priority = sender->priority;
            thp->dpp = sender->dpp;
            AP_INHERIT_CRIT(thp, sender);

            sender->state = STATE_REPLY;    // Must be set before calling block_and_ready()
            snap_time(&sender->timestamp_last_block, 0);
            _TRACE_TH_EMIT_STATE(sender, REPLY);
#if defined(INLINE_BLOCKANDREADY)
            // This is an inline version of block an ready
            // We can use this for non-SMP (no runmask).
            // This also works for AP as we inherit the partition
            thp->next.thread = NULL;
            thp->prev.thread = NULL;
            //thp->restart = NULL;
            set_active_thread(get_cpunum(), thp);
            thp->state = STATE_RUNNING;
            //@@@ Hmm. This inline version of block_and_ready() may cause a small inaccuacy with APS.
            //thp->runcpu = get_cpunum();
            _TRACE_TH_EMIT_STATE(thp, RUNNING);
#else
            block_and_ready(thp);
#endif
        } else {
            if ((chp->flags & QRV_FLG_CHF_FIXED_PRIORITY) == 0) {
                // By default the receiver runs with message driven priority.
                thp->real_priority = thp->priority = sender->priority;
                thp->dpp = sender->dpp;
                AP_INHERIT_CRIT(thp, sender);
            }
            sender->state = STATE_REPLY;    // Must be set before calling block_and_ready()
            _TRACE_TH_EMIT_STATE(sender, REPLY);

            if (cop->flags & COF_NETCON) {
                SETKSTATUS(act, 1);
                if ((sender->flags & QRV_FLG_THR_BUFF_MSG) == 0) {
                    // #### Note: use net_srcmsglen saved above before we switch aspace
                    sender->args.ms.srcmsglen = net_srcmsglen;
                }

                SETKSTATUS(thp, (sender->args.ms.rparts << 16) | cop->scoid);
                ready(thp);
            } else {
                block_and_ready(thp);
            }

            if (thp->timeout_flags & QRV_TIMEOUT_REPLY) {
                // arm the timeout for reply block
                timeout_start(thp);
            }
        }

        // Block the active thread and ready the receiver thread
        sender->blocked_on = cop;

        // Link the now reply blocked sending thread in the reply queue
        LINKPRIL_BEG(chp->reply_queue, sender, tThread);
        ++cop->links;

        return ENOERROR;
    }

    // No-one waiting for a msg
    // If a normal thread
    //     Block the active thread
    //     Link the now send blocked thread into the reply queue
    // If a network thread send
    //     Link the passed vthread into the reply queue
    // Boost the servers priority to the clients if needed.
    if (th_flags == 0) {
        sender->args.ms.smsg = kap->smsg;
        sender->args.ms.sparts = kap->sparts;
        // FUTURE: Make copy of send IOVs
    } else {
        sender->flags |= QRV_FLG_THR_BUFF_MSG;
    }


    if (IMTO(sender, STATE_SEND)) {
        sender->flags &= ~QRV_FLG_THR_BUFF_MSG;
        return ETIMEDOUT;
    }

    lock_kernel();

    // Incoming network Send.
    // We use vtid passed in kap->rparts and _vtid_info passed in kap->rmsg
    if (cop->flags & COF_NETCON) {
        if (sender->flags & QRV_FLG_THR_BUFF_MSG) {
            SETKSTATUS(act, 1);
        } else {
            // Return zero telling the network manager we still need the send data.
            // A _PULSE_CODE_NET_ACK will be sent later when the receive completes.
            sender->args.ms.srcmsglen = net_srcmsglen;
            SETKSTATUS(act, 0);
        }
        sender->state = STATE_SEND;
        snap_time(&sender->timestamp_last_block, 0);
        _TRACE_TH_EMIT_STATE(sender, SEND);
    } else {
        //
        // Don't allow any MsgSend's to processes that are dying.
        // Only have to check here because of code in nano_signal.c
        // - check the comment where we turn on the QRV_FLG_PROC_COREDUMP
        // flag.
        //
        if (chp->process->flags & (QRV_FLG_PROC_TERMING | QRV_FLG_PROC_ZOMBIE | QRV_FLG_PROC_COREDUMP)) {
            return ENXIO;
        }
        // Can't use block(), because 'sender' might not actually be the
        // actives[get_cpunum()] anymore...
        unready(sender, STATE_SEND);
    }

    sender->blocked_on = cop;
    pril_add(&chp->send_queue, sender);
    ++cop->links;

    // To prevent priority inversion, boost all threads in the server
    //
    // for non-APS scheduling: raise prio of thread who last used this channel to at least that of the sender
    //
    // for APS scheduling: also cause the out-of-budget threads to inherit the budget of the sender,
    // but do not inherit the critical state.
    if ((chp->flags & QRV_FLG_CHF_FIXED_PRIORITY) == 0) {
        int i;

        for (i = 0; i < chp->process->threads.nentries; ++i) {
            if (VECP(thp, &chp->process->threads, i) && thp->last_chid == chp->chid) {
                int may_run = may_thread_run(thp);
                if (thp->priority < sender->priority) {
                    adjust_priority(thp, sender->priority, may_run ? thp->dpp : sender->dpp, 1);
                    thp->real_priority = thp->priority;
                } else {
                    if (!may_run) {
                        // server threads are higher prio, but have no budget. So inherit budget only
                        adjust_priority(thp, thp->priority, sender->dpp, 1);
                    }
                }
            }
        }
    }

    return ENOERROR;

  send_fault:
    sender->flags &= ~QRV_FLG_THR_BUFF_MSG;

    return EFAULT;

  rcv_fault:
    sender->flags &= ~QRV_FLG_THR_BUFF_MSG;
    kererr(thp, EFAULT);
    LINKPRIL_REM(thp);
    ready(thp);

    /* Restart the kernel call - same behavior as receive path */
    KERCALL_RESTART(act);

    return ENOERROR;
}

int kdecl ker_msg_sendpulse(tThread * act, struct kerargs_msg_sendpulse *kap)
{
    tConnect *cop;
    tChannel *chp;
    unsigned prio;
    int status;
    tCredential *src, *dst;
    tThread *thp;

    if ((cop = lookup_connect((unsigned)kap->coid)) == NULL || cop->type != TYPE_CONNECTION
        || (chp = cop->channel) == NULL) {
        return EBADF;
    }

    prio = (kap->priority == -1) ? act->priority : ((unsigned)kap->priority & _PULSE_PRIO_PUBLIC_MASK);

    // pulse over QNET
    if (chp == net.chp) {
        _TRACE_COMM_EMIT_SPULSE(act, cop, cop->scoid, prio);
        return net_send_pulse(act, cop, kap->coid, prio, kap->code, kap->value);
    }

    // Revert back to the pre-beta3 practise of allowing pulses across
    // processes based upon permissions
    dst = chp->process->cred;
    if (cop->flags & COF_NETCON) {
        src = cop->un.net.cred;
    } else {
        src = act->process->cred;
    }

    if (!(src->info.euid == 0 ||
          src->info.ruid == dst->info.ruid ||
          src->info.ruid == dst->info.suid ||
          src->info.euid == dst->info.ruid || src->info.euid == dst->info.suid)) {
        return EPERM;
    }

    /*
     * If we have a receive thread on the channel, and there is no other pending
     * pulse (think pulse prio inversion), we can take the shortcut of
     * delivering directly.
     */
    _TRACE_COMM_EMIT_SPULSE(act, cop, cop->scoid | QRV_SIDE_CHANNEL, prio);

    thp = chp->receive_queue;
#if CONFIG_PROCESSORS_MAX > 1 && defined(CONFIG_SMP_MSGOPT)
    while ((thp != NULL) && (thp->internal_flags & QRV_ITF_MSG_DELIVERY)) {
        thp = thp->next.thread;
    }
#endif
    if ((thp != NULL) && (thp->aspace_prp == aspaces_prp[get_cpunum()])
        && (pril_first(&chp->send_queue) == NULL)) {
        /* Receive thread waiting with right aspace -- short-circuit pulse delivery */

        thp->internal_flags &= ~QRV_ITF_RCVPULSE;
        thp->restart = NULL;

        // Yes. Transfer the data.
        status =
            xferpulse(thp, thp->args.ri.rmsg, thp->args.ri.rparts,
                      (uint32_t)kap->code, (uintptr_t)kap->value,
                      (int32_t)(cop->scoid | QRV_SIDE_CHANNEL));

        /*
         * If the receiver asked for a MsgInfo, then stuff it right now
         * since we're in the right aspace from the test above
         */
        if (thp->args.ri.info) {
            // We can use a fast inline version as we know the thread does not
            // have an unblock pending
            //  STUFF_RCVINFO(act, cop, thp->args.ri.info);
            get_rcvinfo(act, -1, cop, thp->args.ri.info);
        }

        lock_kernel();

        SETKSTATUS(thp, 0);

        if (status) {
            kererr(thp, EFAULT);
        }

        // Unlink receive thread from the receive queue and ready it.
        LINKPRIL_REM(thp);

        // By default the receiver runs with message driven priority.
        if (thp->priority != prio && (chp->flags & QRV_FLG_CHF_FIXED_PRIORITY) == 0) {
            adjust_priority(thp, prio, thp->process->default_dpp, 1);
            thp->real_priority = thp->priority;
        } else if (thp->dpp != thp->process->default_dpp) {
            adjust_priority(thp, thp->priority, thp->process->default_dpp, 1);
        }

        /*
         * Note - since this is a user-delivered pulse, it cannot have
         * the VTID flag on
         * @@Add assert
         */
        ready(thp);

        return (status ? ESRVRFAULT : EOK);

    } else {
        // FIXME: If we're going to mess with pulse_souls.flags, we have to lock
        // the kernel.  But this is a high-runner path, so we'd really like to delay
        // the lock as much as possible.  A better solution might be to pass some
        // information down through the pulse_deliver function so that it tweaks
        // the pulse_souls.flags value after it has to lock for other reasons.
        // But that's a bigger fix for another day.  If/when that gets implemented,
        // look for other places in the code where pulse_souls.flags is tweaked, as
        // we might re-use the mechanism rather than changing pulse_souls.flags which
        // is a bit of a hack.
        lock_kernel();
        // Since this is a user request for a pulse and can handle
        // an error return, we shouldn't delve into the critical list
        //  - save the critical heap for important pulses like hwintrs
        // and CPU exception fault delivery
        pulse_souls.flags &= (uint8_t)(~(unsigned)SOUL_CRITICAL);
        status = pulse_deliver(chp, prio, kap->code, (uintptr_t)kap->value,
                               (intptr_t)(cop->scoid | QRV_SIDE_CHANNEL), 0);
        pulse_souls.flags |= SOUL_CRITICAL;

        if (status) {
            return status;
        }
    }

    return EOK;
}

int kdecl ker_msg_receivev(tThread * act, struct kerargs_msg_receivev *kap)
{
    tChannel *chp;
    tConnect *cop;
    tThread *thp;
    tThread **owner;
    int tid;
    unsigned chid;
    unsigned tls_flags;
    tVector *chvec;

    chid = (unsigned)(act->last_chid = kap->chid);  // Used for priority boost
    chvec = &act->process->chancons;

    if (chid & QRV_GLOBAL_CHANNEL) {
        chid &= ~QRV_GLOBAL_CHANNEL;
        chvec = &chgbl_vector;
    }
    if ((chp = vector_lookup(chvec, chid)) == NULL || chp->type != TYPE_CHANNEL) {
        lock_kernel();
        return ESRCH;
    }

    if (kap->info) {
        WR_VERIFY_PTR(act, kap->info, sizeof(*kap->info));
        // NOTE:
        // Make sure the receive info pointer is valid. Note that we need some
        // extra checks in the mainline when filling in the rcvinfo (this is no
        // longer done in specret).
        //
        // Note: we don't probe the whole buffer, rather touch start and end,
        // which is faster and sufficient
        //
        WR_PROBE_INT(act, kap->info, 1);
        WR_PROBE_INT(act, &kap->info->reserved, 1);
    }

    if (chp->flags & (QRV_FLG_CHF_ASYNC | QRV_FLG_CHF_GLOBAL)) {
        /* Async/global channels not supported in QRV-OS */
        return ENOSYS;
    }

    /*
     * Validate incoming IOVs and calculate receive length
     */
    if (kap->rparts >= 0) {
        size_t len = 0;
        size_t len_last = 0;
        iov_t *iov = kap->rmsg;
        int rparts = kap->rparts;

        if (kap->rparts != 0) {
            if (!WITHIN_BOUNDARY
                ((uintptr_t) iov, (uintptr_t) (&iov[rparts]), act->process->boundary_addr)) {
                return EFAULT;
            }
        }

        // Calculate receive length -- even if not requested, we use it for msginfo
        // Do boundary check
        while (rparts) {
            uintptr_t base, last;

            len += GETIOVLEN(iov);
            if (len < len_last) {
                /*overflow. excessively long user iov_t, possibly overlayed. pr62575 */
                return EOVERFLOW;
            }
            len_last = len;
            base = (uintptr_t) GETIOVBASE(iov);
            last = base + GETIOVLEN(iov) - 1;
            if (((base > last) || !WITHIN_BOUNDARY(base, last, act->process->boundary_addr))
                && (GETIOVLEN(iov) != 0)) {
                return EFAULT;
            }
            ++iov;
            --rparts;
        }
        act->args.ms.srcmsglen = (uint32_t)len;
    } else {
        // Single part -- validate receive address
        uintptr_t base, last;
        base = (uintptr_t) kap->rmsg;
        last = base + (unsigned)(-kap->rparts) - 1;
        if ((base > last) || !WITHIN_BOUNDARY(base, last, act->process->boundary_addr)) {
            // We know length is non-zero from test above
            return EFAULT;
        }
        act->args.ms.srcmsglen = (uint32_t)(-kap->rparts);
    }


  restart:
    // Was there was a waiting thread or pulse on the channel?
    thp = pril_first(&chp->send_queue);
  restart2:
    if (thp) {
        int xferstat;
        unsigned type = TYPE_MASK(thp->type);

        // Yes. There is a waiting message.
        if ((type == TYPE_PULSE) || (type == TYPE_VPULSE)) {
            tPulse *pup = (tPulse *) (void *) thp;

            act->restart = NULL;
            xferstat = xferpulse(act, kap->rmsg, kap->rparts,
                                 (uint32_t)pup->code, pup->value, (int32_t)pup->id);

            if (type == TYPE_VPULSE) {
                thp = (tThread *) pup->id;
                get_rcvinfo(thp, -1, thp->blocked_on, kap->info);
            }

            lock_kernel();
            act->timeout_flags = 0;

            // By default the receiver runs with message driven priority.
            // RUSH: Fix for partition inheritance
            if (act->priority != pup->priority && (chp->flags & QRV_FLG_CHF_FIXED_PRIORITY) == 0) {
                adjust_priority(act, pup->priority, act->process->default_dpp, 1);
                act->real_priority = act->priority;
            } else if (act->dpp != act->process->default_dpp) {
                adjust_priority(act, act->priority, act->process->default_dpp, 1);
            }

            pulse_remove(chp->process, &chp->send_queue, pup);

            if ((thp = act->client) != 0) {
                /* need to clear client's server field */
                act->client = 0;
                thp->args.ms.server = 0;
            }

            if (xferstat) {
                return EFAULT;
            }
            _TRACE_COMM_IPC_RET(act);

            return EOK;
        }

        // If the receive request was for a pulse only, keep checking the list..
        if (KTYPE(act) == __KER_MSG_RECEIVEPULSEV) {
            thp = thp->next.thread;
            goto restart2;
        }

#if CONFIG_PROCESSORS_MAX > 1 && defined(CONFIG_SMP_MSGOPT)
        // If thp is in the xfer status in another CPU, try next one
        if (thp->internal_flags & QRV_ITF_MSG_DELIVERY) {
            thp = thp->next.thread;
            goto restart2;
        }
#endif

        // If an immediate timeout was specified we unblock the sender.
        if (IMTO(thp, STATE_REPLY)) {
            lock_kernel();
            force_ready(thp, ETIMEDOUT);
            unlock_kernel();
            KER_PREEMPT(act, ENOERROR);
            goto restart;
        }

        if (thp->flags & QRV_FLG_THR_BUFF_MSG) {
            xferstat =
                xfer_cpy_diov(act, kap->rmsg, thp->args.msbuff.buff, kap->rparts,
                              thp->args.msbuff.msglen);
        } else {
            act->args.ri.rmsg = kap->rmsg;
            act->args.ri.rparts = kap->rparts;

            START_SMP_XFER(act, thp);

            xferstat = xfermsg(act, thp, 0, 0);

            lock_kernel();
            END_SMP_XFER(act, thp);

#if CONFIG_PROCESSORS_MAX > 1 && defined(CONFIG_SMP_MSGOPT)
            if (thp->internal_flags & QRV_ITF_MSG_FORCE_RDY) {
                force_ready(thp, KSTATUS(thp));
                thp->internal_flags &= ~QRV_ITF_MSG_FORCE_RDY;
                KERCALL_RESTART(act);
                act->restart = 0;
                return ENOERROR;
            }
            if (act->flags & (QRV_FLG_THR_SIG_ACTIVE | QRV_FLG_THR_CANCELSELF)) {
                KERCALL_RESTART(act);
                act->restart = 0;
                return ENOERROR;
            }
#endif
        }

        if (xferstat) {
            lock_kernel();

            // Only a send fault will unblock the sender.
            if (xferstat & XFER_SRC_FAULT) {
                // Let sender know it faulted and restart receive.
                force_ready(thp, EFAULT);
                unlock_kernel();
                KER_PREEMPT(act, ENOERROR);
                goto restart;
            }

            if ((thp = act->client) != 0) {
                /* need to clear client's server field */
                act->client = 0;
                thp->args.ms.server = 0;
            }

            // Let receiver and sender know reason for fault.
            act->timeout_flags = 0;
            return EFAULT;
        }

        if (TYPE_MASK(thp->type) == TYPE_VTHREAD) {
            tid = thp->args.ri.rparts;
        } else {
            tid = (int)thp->tid; /* tid fits in int, used in rcvid calculation */
        }
        cop = thp->blocked_on;
        if (thp->args.ms.srcmsglen == ~0U) {
            // This should never occur with the new code
            crash();
            /* NOTREACHED */
            thp->args.ms.srcmsglen = thp->args.ms.msglen;
        }

        // If the receive specified an info buffer stuff it as well.
        // thp->args.ms.msglen was set by xfermsg
        if (kap->info) {
            //  get_rcvinfo(thp, -1, cop, kap->info);
            STUFF_RCVINFO(thp, cop, kap->info);
            if (thp->flags & QRV_FLG_THR_BUFF_MSG) {
                if (kap->info->msglen > act->args.ms.srcmsglen)
                    kap->info->msglen = act->args.ms.srcmsglen;
            }
        }

        lock_kernel();
        _TRACE_COMM_IPC_RET(act);
        act->timeout_flags = 0;
        act->restart = NULL;

        // Because QRV_FLG_THR_RCVINFO and QRV_FLG_THR_SHORT_MSG will not be set, set this to NULL
        thp->restart = NULL;

        if (act->client != 0) {
            /* need to clear client's server field */
            act->client->args.ms.server = 0;
        }
        thp->args.ms.server = act;
        act->client = thp;

        pril_rem(&chp->send_queue, thp);
        if (thp->state == STATE_SEND) {
            thp->state = STATE_REPLY;
            snap_time(&thp->timestamp_last_block, 0);
            _TRACE_TH_EMIT_STATE(thp, REPLY);
            SETKSTATUS(act, (tid << 16) | cop->scoid);
        } else {
            thp->state = STATE_NET_REPLY;
            _TRACE_TH_EMIT_STATE(thp, NET_REPLY);
            SETKSTATUS(act, -((tid << 16) | cop->scoid));
        }
        LINKPRIL_BEG(chp->reply_queue, thp, tThread);

        // By default the receiver runs with message driven priority.
        // RUSH: Fix for partition inheritance
        if ((act->priority != thp->priority || act->dpp != thp->dpp)
            && (chp->flags & QRV_FLG_CHF_FIXED_PRIORITY) == 0) {
            AP_INHERIT_CRIT(act, thp);
            adjust_priority(act, thp->priority, thp->dpp, 1);
            if (act->real_priority != act->priority)
                act->real_priority = act->priority;
        } else {
            AP_CLEAR_CRIT(act);
        }

        return ENOERROR;
    }

    // No-one waiting for a msg so block
    tls_flags = TLS_FLAGS_SAFE(act);
    lock_kernel();
    _TRACE_COMM_IPC_RET(act);

    if ((thp = act->client) != 0) {
        /* need to clear client's server field */
        act->client = 0;
        thp->args.ms.server = 0;
    }

    if (IMTO(act, STATE_RECEIVE)) {
        return ETIMEDOUT;
    }

    if (PENDCAN(tls_flags)) {
        SETKIP_FUNC(act, act->process->canstub);
        return ENOERROR;
    }

    // Can't call block() here, because act may not be actives[get_cpunum()]
    // anymore - if the sender faulted, we call force_ready() above and
    // that might change actives[get_cpunum()]
    unready(act, STATE_RECEIVE);

    // End inheritance of partition and critical state. This must be after block() so that we microbill
    // the partition we where running in before we reset to the original partition. PR26990
    act->dpp = act->orig_dpp;
    AP_CLEAR_CRIT(act);

    act->blocked_on = chp;
    act->args.ri.rmsg = kap->rmsg;
    act->args.ri.rparts = kap->rparts;
    act->args.ri.info = kap->info;

    // Add to the receive queue, put pulse only receives at the end of
    // the list so the ker_msg_send() only has to check the head of the list
    owner = &chp->receive_queue;
    if (KTYPE(act) == __KER_MSG_RECEIVEPULSEV) {
        act->internal_flags |= QRV_ITF_RCVPULSE;
        for (;;) {
            thp = *owner;
            if (thp == NULL)
                break;
            if (thp->internal_flags & QRV_ITF_RCVPULSE)
                break;
            owner = &thp->next.thread;
        }
    }
    LINKPRIL_BEG(*owner, act, tThread);
    return ENOERROR;
}


int kdecl ker_msg_replyv(tThread * act, struct kerargs_msg_replyv *kap)
{
    tConnect *cop;
    tThread *thp;
    int xferstat, status;
    unsigned flags = 0;

    // Future: Think about an inline version of this for speed
    if ((cop = lookup_rcvid((tKerArgs *) (void *) kap, kap->rcvid, &thp)) == NULL) {
        return ENOERROR;
    }

    // Make sure thread is replied blocked on a channel owned by this process.
    if (thp->state != STATE_REPLY && thp->state != STATE_NET_REPLY) {
        return ESRCH;
    }

    // See comment in ker_msg_error about ChannelDestroy handling.  This is a placeholder to
    // make sure that no-one changes qnet to call MsgReply rather than MsgError
    CRASHCHECK(_TRACE_GETSYSCALL(thp->syscall) == __KER_CHANNEL_DESTROY);

    // Verify that the message has been fully received, and that the receiving
    // thread has completed any specialret() processing that needs to be done.
    if (thp->internal_flags & QRV_ITF_SPECRET_PENDING) {
        return ESRCH;
    }

    if (thp->blocked_on != cop) {
        tConnect *cop1 = cop;
        cop = thp->blocked_on;
        if ((cop->flags & COF_VCONNECT) == 0 || cop->un.lcl.cop != cop1) {
            return ESRCH;
        }
    }

    if (thp->internal_flags & QRV_ITF_UNBLOCK_QUEUED) {
        remove_unblock(thp, cop, kap->rcvid);
        // no need to keep kernel locked after the unblock pulse is removed
        if (get_inkernel() & INKERNEL_LOCK) {
            unlock_kernel();
            KER_PREEMPT(act, ENOERROR);
        }
    }

    thp->flags &= ~(QRV_FLG_THR_BUFF_MSG | QRV_FLG_THR_SHORT_MSG);

    if (kap->sparts != 0) {
        /* Reply IOVs */
        if (kap->sparts < 0) {
            // Single part -- do the boundary check and copy if short message
            uintptr_t base, last;
            int len;

            base = (uintptr_t) kap->smsg;
            len = -kap->sparts;
            last = base + (unsigned)len - 1;
            if ((base > last) || !WITHIN_BOUNDARY(base, last, act->process->boundary_addr)) {
                // We know length is non-zero from test above
                xferstat = XFER_SRC_FAULT;
                goto xfer_err;
            }
            if (len <= sizeof(thp->args.msbuff.buff)) {
                if ((xferstat =
                     xfer_memcpy(thp->args.msbuff.buff, (char *) base,
                                 thp->args.msbuff.msglen = (uint32_t)len))) {
                    goto xfer_err;
                }
                flags = QRV_FLG_THR_BUFF_MSG;
            }
        } else if (kap->sparts == 1) {
            // Single iov_t -- do the boundary check and copy if short message
            uintptr_t base, last, len;

            base = (uintptr_t) GETIOVBASE(kap->smsg);
            len = GETIOVLEN(kap->smsg);
            last = base + len - 1;
            if (((base > last) || !WITHIN_BOUNDARY(base, last, act->process->boundary_addr))
                && (len != 0)) {
                xferstat = XFER_SRC_FAULT;
                goto xfer_err;
            }
            if (len <= sizeof(thp->args.msbuff.buff)) {
                if ((xferstat =
                     xfer_memcpy(thp->args.msbuff.buff, (char *) base, thp->args.ms.msglen =
                                 (uint32_t)len))) {
                    goto xfer_err;
                }
                flags = QRV_FLG_THR_BUFF_MSG;
            }
        } else {
            // Multi iov_t case
            size_t len = 0;
            size_t len_last = 0;
            iov_t *iov = kap->smsg;
            int sparts = kap->sparts;

            // Calculate reply length -- even if not requested, it is almost free
            // Also do boundary check
            while (sparts) {
                uintptr_t base, last;

                len += GETIOVLEN(iov);
                if (len < len_last) {
                    /*overflow. excessively long user iov_t, possibly overlayed. pr62575 */
                    xferstat = XFER_SRC_FAULT;
                    goto xfer_err;
                }
                len_last = len;
                base = (uintptr_t) GETIOVBASE(iov);
                last = base + GETIOVLEN(iov) - 1;
                if (((base > last) || !WITHIN_BOUNDARY(base, last, act->process->boundary_addr))
                    && (GETIOVLEN(iov) != 0)) {
                    xferstat = XFER_SRC_FAULT;
                    goto xfer_err;
                }
                ++iov;
                --sparts;
                // TODO: cache iov_t copy for deferred send (only needed if no receiver)
                //if(niov < _NUM_CACHED_SEND_IOV) {
                //  act->args.ms.siov[niov] = *iov;
                //}
            }
            if (len <= sizeof(thp->args.msbuff.buff)) {
                size_t pos = 0;
                iov = kap->smsg;
                sparts = kap->sparts;
                // Multi-iov_t incoming message that is short
                // Optimization -- need memcpy_siov for efficiency
                while (sparts) {
                    if ((xferstat =
                         xfer_memcpy(&thp->args.msbuff.buff[pos], GETIOVBASE(iov),
                                     GETIOVLEN(iov)))) {
                        goto xfer_err;
                    }

                    pos += GETIOVLEN(iov);
                    iov++;
                    sparts--;
                }
                thp->args.ms.msglen = (uint32_t)len;
                flags = QRV_FLG_THR_BUFF_MSG;
            }
        }

        /*
         * Up-front work is now done. There are a few things set:
         *  - incoming reply IOVs are verified for boundary
         *  - if short message, it has been copied into thp's short buffer
         *  - flags is either zero (long message) or QRV_FLG_THR_BUFF_MSG if short
         */

        // This is a long message
        if (flags == 0) {
            act->args.ms.smsg = kap->smsg;
            act->args.ms.sparts = kap->sparts;
            START_SMP_XFER(act, thp);
            // Yes. Transfer the data.
            xferstat = xfermsg(thp, act, 0, 0);
            lock_kernel();
            END_SMP_XFER(act, thp);

#if CONFIG_PROCESSORS_MAX > 1 && defined(CONFIG_SMP_MSGOPT)
            if (thp->internal_flags & QRV_ITF_MSG_FORCE_RDY) {
                _TRACE_COMM_EMIT_REPLY(thp, cop, thp->tid + 1);
                /* it could be channel destroy */
                force_ready(thp, KSTATUS(thp));
                thp->internal_flags &= ~QRV_ITF_MSG_FORCE_RDY;
                KERCALL_RESTART(act);
                act->restart = 0;
                return ENOERROR;
            }
#endif
        } else {

            // Short message. We only do something if there is no target aspace --
            // reply to proc case. Else, this is handled in specret.
            if (thp->aspace_prp == NULL) {
                xferstat =
                    xfer_cpy_diov(thp, thp->args.ri.rmsg, thp->args.msbuff.buff,
                                  thp->args.ri.rparts, thp->args.msbuff.msglen);
                lock_kernel();
            } else {
                xferstat = 0;
                lock_kernel();
                thp->blocked_on = thp;
                thp->flags |= (QRV_FLG_THR_BUFF_MSG | QRV_FLG_THR_SHORT_MSG);
            }
        }
        _TRACE_COMM_EMIT_REPLY(thp, cop, thp->tid + 1);
    } else {                    // Zero-length reply -- common case
        xferstat = 0;
        lock_kernel();
        _TRACE_COMM_EMIT_REPLY(thp, cop, thp->tid + 1);
    }


    thp->flags &= ~QRV_FLG_THR_UNBLOCK_REQ;

    if (thp->args.ms.server != 0) {
        thp->args.ms.server->client = 0;
        thp->args.ms.server = 0;
    }

    if (xferstat)
        goto xfer_err;

    thp->restart = act->restart = NULL;

    LINKPRIL_REM(thp);
    if (--cop->links == 0) {
        connect_detach(cop, thp->priority);
    }

    ready(thp);
    SETKSTATUS(thp, (unsigned)kap->status);

    return EOK;

  xfer_err:

    // Fault -- determine if this is sender or replyer.
    // If replier faulted let him know and abort the operation
    // and wakup the sender with an error.
    status = (xferstat & XFER_SRC_FAULT) ? ESRVRFAULT : EFAULT;
    kererr(thp, status);
    LINKPRIL_REM(thp);
    thp->flags &= ~(QRV_FLG_THR_BUFF_MSG | QRV_FLG_THR_SHORT_MSG);

    if (--cop->links == 0) {
        connect_detach(cop, thp->priority);
    }
    ready(thp);

    return status;
}

int kdecl ker_msg_error(tThread * act, struct kerargs_msg_error *kap)
{
    tConnect *cop;
    tThread *thp;

    if ((cop = lookup_rcvid((tKerArgs *) (void *) kap, kap->rcvid, &thp)) == NULL) {
        return ENOERROR;
    }

    // Make sure thread is replied blocked on a channel owned by this process.
    if (thp->state != STATE_REPLY && thp->state != STATE_NET_REPLY) {
        return ESRCH;
    }

    // Verify that the message has been fully received, and that the receiving
    // thread has completed any specialret() processing that needs to be done.
    if (thp->internal_flags & QRV_ITF_SPECRET_PENDING) {
        return ESRCH;
    }

    if (thp->blocked_on != cop) {
        tConnect *cop1 = cop;
        cop = thp->blocked_on;
        if ((cop->flags & COF_VCONNECT) == 0 || cop->un.lcl.cop != cop1) {
            return ESRCH;
        }
    }

    if (thp->internal_flags & QRV_ITF_UNBLOCK_QUEUED) {
        remove_unblock(thp, cop, kap->rcvid);
    }

    lock_kernel();

    if (thp->args.ms.server != 0) {
        thp->args.ms.server->client = 0;
        thp->args.ms.server = 0;
    }

    thp->flags &= ~(QRV_FLG_THR_BUFF_MSG | QRV_FLG_THR_UNBLOCK_REQ);
    if (kap->err == ERESTART) {
        CRASHCHECK(TYPE_MASK(thp->type) != TYPE_THREAD);
        SETKIP(thp, KIP(thp) - KER_ENTRY_SIZE);
    } else {
        if (_TRACE_GETSYSCALL(thp->syscall) == __KER_CHANNEL_DESTROY) {
            /* you may think we're crazy... but... ok, we ARE, but it's for the best, really.
             *
             * The only way we could be doing a MsgError on a thread that is really calling ChannelDestroy is
             * if we were handling the destruction of channel which has off-node connections, and net_send2
             * had to deal with the qnet manager.  It's now doing a MsgError to let us know the status of
             * that message.  Unfortunately, the status field will overwrite the syscall type field of the
             * thread, which will mean that he will restart his kernel call with the wrong kernel call number!
             *
             * Aiieeeeee!
             */
            if (kap->err != EOK) {
                KerextSlogf(_SLOG_SETCODE(_SLOGC_QNET, 0), _SLOG_INFO,
                            "Qnet ChannelDestroy failed %d", kap->err);
            }
        } else {
            kererr(thp, kap->err);
        }
    }
    _TRACE_COMM_EMIT_ERROR(thp, cop, thp->tid + 1);

    LINKPRIL_REM(thp);
    if (--cop->links == 0) {
        connect_detach(cop, thp->priority);
    }
    ready(thp);

    act->restart = NULL;
    return EOK;
}

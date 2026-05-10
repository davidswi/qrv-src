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
#include "externs.h"

/* Isolate the lowest set bit (two's complement; C17 mandates this) */
#define GET_BOTTOM_BIT( v )	(((v) & ((v)-1)) ^ (v))

//
// This routine is called when we are about to return from the kernel and
// return to a thread when we discover special processing has to be done. This

// usually involves writing to the threads address space. We hold off till
// here because at this point we know we have addressability to the thread.
//
void specialret_attr specialret(tThread * thp)
{
    int flags;

    // The following code may fault since it accesses user memory.
    // If the global inspecret is set then the fault handler takes
    // special action. It overrides the INKERNEL_LOCKED flag and
    // allows a page to be allocated or brought in (dynamic stack
    // growth/paging) or if a true fault then the special return
    // flag in the thread which caused the fault is cleared and
    // a signal is set on the thread.
    //
#ifndef NDEBUG
    if (get_inkernel() & INKERNEL_SPECRET)
        crash();
#endif
    specret_kernel();

    while ((flags = (thp->flags & QRV_FLG_THR_SPECRET_MASK))) {
        unlock_kernel();
        SPECRET_PREEMPT(thp);
        switch ((inspecret = GET_BOTTOM_BIT(flags))) {

        case QRV_FLG_THR_TO_BE_STOPPED:{
                lock_kernel();
                thp->flags &= ~QRV_FLG_THR_TO_BE_STOPPED;
                thp->state = STATE_STOPPED;
                _TRACE_TH_EMIT_STATE(thp, STOPPED);
                block();
                break;
            }

        case QRV_FLG_THR_RCVINFO:{
                struct _msg_info *mep = thp->args.ri.info;
                tConnect *cop = thp->args.ri.cop;
                tThread *thp2 = thp->args.ri.thp;

                if (cop->channel->flags & QRV_FLG_CHF_GLOBAL) {
                    mep->priority = (_Int16t)thp->args.ri.value;
                    mep->msglen = (_Uint32t)thp->args.ri.id;
                } else {
                    get_rcvinfo(thp2, -1, cop, mep);
                    if ((thp->flags & QRV_FLG_THR_SHORT_MSG) == 0) {
                        // If there is no short message, remove the connection
                        // of the client thread to the server thread.
                        lock_kernel();
                        thp2->restart = 0;
                        // Clear the flag that indicates we (the client) need data from thp2's
                        // (the sender's) control block.
                        thp2->internal_flags &= ~QRV_ITF_SPECRET_PENDING;
                    } else {
                        if ((_Uint32t)xferlen(thp, thp->args.ri.rmsg, thp->args.ri.rparts) < mep->msglen) {
                            mep->msglen = (_Uint32t)xferlen(thp, thp->args.ri.rmsg, thp->args.ri.rparts);
                        }
                    }
                }
                thp->flags &= ~QRV_FLG_THR_RCVINFO;

                break;
            }

        case QRV_FLG_THR_SHORT_MSG:{
                int status = 0;
                tThread *thp2 = thp->blocked_on;

#ifndef NDEBUG
// We (thp) are receiving a short message.  If thp==thp2, then this is a MsgReply.
// If thp!=thp2 then this is a MsgSend and thp2 is the sender.  thp2 better be
// in state reply-blocked when we (the receiver) start to run.
                if (thp != thp2 && thp2->state != STATE_REPLY && thp2->state != STATE_NET_REPLY)
                    crash();
#endif

                status =
                    xfer_cpy_diov(thp, thp->args.ri.rmsg, thp2->args.msbuff.buff,
                                  thp->args.ri.rparts, thp2->args.msbuff.msglen);

                lock_kernel();
                thp->flags &= ~(QRV_FLG_THR_SHORT_MSG | QRV_FLG_THR_BUFF_MSG);

                // Clear the flag that indicates we (the client) need data from thp2's
                // (the sender's) control block.
                if (thp != thp2) {
                    thp2->internal_flags &= ~QRV_ITF_SPECRET_PENDING;
                }
                // Since QRV_FLG_THR_RCVINFO is higher priority, we can always
                // clear the client connection to the server thread.
                thp2->restart = 0;

                if (status) {
                    kererr(thp, EFAULT);
                    if (thp != thp2) {
                        /* thp is the server and thp2 is the client,
                           this is a server fault during receiving */
                        force_ready(thp2, ESRVRFAULT);
                    }
                }
                break;
            }

        case QRV_FLG_THR_PULSE:{
                int status;

                status = xferpulse(thp, thp->args.ri.rmsg, thp->args.ri.rparts,
                                   (uint32_t)thp->args.ri.code, thp->args.ri.value, (int32_t)thp->args.ri.id);

                lock_kernel();
                thp->flags &= ~QRV_FLG_THR_PULSE;
                if (status) {
                    kererr(thp, EFAULT);
                }

                break;
            }

        case QRV_FLG_THR_NANOSLEEP:{
                /* use memcpy to avoid f.p. on PPC */
                if (thp->args.to.timeptr) {
                    memcpy(thp->args.to.timeptr,
                           &thp->args.to.left.nsec, sizeof(*thp->args.to.timeptr));
                }

                thp->flags &= ~QRV_FLG_THR_NANOSLEEP;
                break;
            }

        case QRV_FLG_THR_JOIN:{
                if (thp->args.jo.statusptr) {
                    *thp->args.jo.statusptr = thp->args.jo.status;
                }

                thp->flags &= ~QRV_FLG_THR_JOIN;
                break;
            }

        case QRV_FLG_THR_WAAA:
            thread_specret(thp);
            break;

        case QRV_FLG_THR_ACQUIRE_MUTEX:{
                // We need to save status since sync_mutex_lock() will probably
                // set it to zero. In the case of a condvar timeout we need
                // to preserve it.
                int status = (int)KSTATUS(thp);
                sync_t *mutex = thp->args.mu.mutex;

                CRASHCHECK(mutex == NULL);

                sync_mutex_lock(thp, mutex,
                                (thp->
                                 flags & QRV_FLG_THR_MUTEX_CEILING) ? _MUTEXLOCK_FLAGS_NOCEILING : 0);

                if (thp->state == STATE_RUNNING) {
                    // We got the mutex, update the count. Normally incr is
                    // zero, but it'll be one if this mutex is being used
                    // with a condvar wait
                    mutex->count += thp->args.mu.incr;
                }
                // Timeout always overrides success on getting the mutex.
                if (status == ETIMEDOUT) {
                    SETKSTATUS(thp, status);
                }

                thp->flags &= ~QRV_FLG_THR_ACQUIRE_MUTEX;
                break;
            }

        case QRV_FLG_THR_CANCELSELF:{
                lock_kernel();
                thp->flags |= QRV_FLG_THR_KERERR_SET;
                SETKIP_FUNC(thp, thp->process->canstub);
                thp->flags &= ~QRV_FLG_THR_CANCELSELF;
                break;
            }

        case QRV_FLG_THR_MUTEX_CEILING:{
                tSync *syp;
                unsigned ceiling_old;
                int ret;

                if ((syp = sync_lookup(thp->args.mu.mutex, QRV_SYNC_MUTEX_FREE)) == NULL) {
                    break;
                }

                lock_kernel();
                ret = mutex_set_prioceiling(syp, thp->args.mu.ceiling, &ceiling_old);
                sync_mutex_unlock(thp, thp->args.mu.mutex, 0);
                if (ret == ENOERROR) {
                    SETKSTATUS(thp, ceiling_old);
                } else {
                    kererr(thp, ret);
                }
                break;
            }

        case QRV_FLG_THR_KILLSELF:
            lock_kernel();
            thp->flags &= ~QRV_FLG_THR_KILLSELF;
            thp->flags |= QRV_FLG_THR_DETACHED;
            thread_destroy(thp);
            break;

        default:
#ifndef NDEBUG
            crash();
#endif
            break;
        }
        if (thp != get_active_thread(get_cpunum()) || (get_inkernel() & INKERNEL_SPECRET) == 0) {
            break;
        }
    }

    lock_kernel();
    unspecret_kernel();
    thp->restart = 0;
}

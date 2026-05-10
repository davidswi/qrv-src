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


tPulse *rdecl pulse_add(tProcess * prp, tPrilHead * queue, unsigned priority, int code, uintptr_t value, intptr_t id)
{
    tPulse *pup;

    if ((unsigned)priority & _PULSE_PRIO_REPLACE) {
        pup = pril_find_insertion(queue, (unsigned)priority | _PULSE_PRIO_HEAD);
        // Scan the queue and replace if priority and code match.
        while ((pup != NULL) && (pup->priority == (uint8_t) priority)) {
            if ((pup->code == (int8_t) code) && (pup->id == id)) {
                pup->value = value;
                overrun = 1;
                return pup;
            }
            pup = pril_next(pup);
        }
    } else {
        pup = pril_find_insertion(queue, (unsigned)priority);
        if ((pup != NULL)
            && (pup->code == (int8_t) code)
            && (pup->id == id)
            && (pup->value == value)
            && (pup->count < _PULSE_COUNT_MAX)) {
            // We can compress this pulse
            ++pup->count;
            return pup;
        }
    }

    // Allocate a pulse entry.
    pup = object_alloc(prp, &pulse_souls);
    if (pup == NULL) {
        if ((kopt.loglevel >= 2) && (pulse_souls.flags & SOUL_CRITICAL)) {
            kprintf("No memory for pulse (%d,%d,%d) - dropped.\n", code, value, id);
            DebugKDBreak();
        }
        return NULL;
    }
    // Initialize it.
    if ((unsigned)priority & _PULSE_PRIO_VTID) {
        pup->type = TYPE_VPULSE;
    } else {
        pup->type = TYPE_PULSE;
    }
    if ((unsigned)priority & _PULSE_PRIO_BOOST) {
        pup->type |= TYPE_FLAG_FIRST;
    }
    pup->count = 1;
    pup->priority = (uint8_t) priority;
    pup->code = (int8_t)code;
    pup->value = value;
    pup->id = id;

    // Enqueue it.

    // FUTURE: pril_find_insertion() could have returned some information
    // about the PRIL state that would have made it possible to call a
    // different routine from pril_add() making use of the info and doing
    // the insertion faster. Something for another day....
    pril_add(queue, pup);

    return pup;
}


int rdecl
pulse_deliver(tChannel * chp, unsigned priority, int code, uintptr_t value, intptr_t id, unsigned pulse_flags)
{
// pulse_flags are an or-ing of kermacros.h: PULSE_DELIVER_*_FLAG
    tThread *thp;
    unsigned prio = priority & 0xff;

    if ((prio == 0) || (prio > NUM_PRI - 1)) {
        return EINVAL;
    }
    // Was there was a waiting thread on the channel?
    thp = chp->receive_queue;
#if CONFIG_PROCESSORS_MAX > 1 && defined(CONFIG_SMP_MSGOPT)
    while ((thp != NULL) && (thp->internal_flags & QRV_ITF_MSG_DELIVERY)) {
        thp = thp->next.thread;
    }
#endif
    if (thp != NULL) {
        int status = 0;

        thp->internal_flags &= ~QRV_ITF_RCVPULSE;
        thp->restart = NULL;

        // Yes. Transfer the data.
        if (((get_inkernel() & (INKERNEL_LOCK | INKERNEL_NOW)) == INKERNEL_NOW)
            && thp->aspace_prp == aspaces_prp[get_cpunum()]) {
            status = xferpulse(thp, thp->args.ri.rmsg, thp->args.ri.rparts, (uint32_t)code, value, (int32_t)id);
            lock_kernel();
        } else {
            if (get_inkernel() & INKERNEL_NOW) {    // We also get called from an irq handler.
                lock_kernel();
            }
            thp->args.ri.code = (int8_t)code;
            thp->args.ri.value = value;
            thp->args.ri.id = id;
            thp->flags |= QRV_FLG_THR_PULSE;
        }

        SETKSTATUS(thp, 0);

        if (status) {
            kererr(thp, EFAULT);
        }
        // Unlink receive thread from the receive queue and ready it.
        LINKPRIL_REM(thp);

        // By default the receiver runs with message driven priority.
        if (thp->priority != prio && (chp->flags & QRV_FLG_CHF_FIXED_PRIORITY) == 0) {
            thp->real_priority = thp->priority = (uint8_t)prio;
        }

        if ((unsigned)priority & _PULSE_PRIO_VTID) {
            thp->flags |= QRV_FLG_THR_RCVINFO;
            // If the caller set the priority to _PULSE_PRIO_VTID, then they passed in
            // the sender's tThread object as an id (this is done in net_send2)
            thp->args.ri.thp = (tThread *) id;
            thp->args.ri.cop = thp->args.ri.thp->blocked_on;
            // indicate that there is a receiver depending on data in our tThread object
            ((tThread *) id)->internal_flags |= QRV_ITF_SPECRET_PENDING;
        }
        if (pulse_flags & PULSE_DELIVER_APS_CRITICAL_FLAG) {
            AP_MARK_THREAD_CRITICAL(thp);
        }
        ready(thp);
        return status ? ESRVRFAULT : EOK;
    }
    //Fail any pulse delivery attempt to a dying process.
    if (chp->process->flags & (QRV_FLG_PROC_TERMING | QRV_FLG_PROC_ZOMBIE | QRV_FLG_PROC_COREDUMP)) {
        return ENXIO;
    }

    if (get_inkernel() & INKERNEL_NOW) {    // We also get called from an irq handler.
        lock_kernel();
    }
    // No-one waiting for a msg,
    // we loose the _PULSE_DELIVER_APS_CRITICAL state at this point. PR27529
    if (pulse_add(chp->process, &chp->send_queue, priority, code, value, id)) {
        // To prevent priority inversion, boost all threads in the server
        if ((chp->flags & QRV_FLG_CHF_FIXED_PRIORITY) == 0) {
            int i;
            //note adjust prios, but do not inherit APS partition or APS critical state
            for (i = 0; i < chp->process->threads.nentries; ++i) {
                if (VECP(thp, &chp->process->threads, i) && thp->priority < prio
                    && thp->last_chid == chp->chid) {
                    adjust_priority(thp, prio, thp->dpp, 1);
                    thp->real_priority = thp->priority;
                }
            }
        }

        return EOK;
    }

    return EAGAIN;
}


void rdecl pulse_remove(tProcess * prp, tPrilHead * queue, tPulse * pup)
{
    if (--pup->count == 0) {
        pril_rem(queue, pup);
        object_free(prp, &pulse_souls, pup);
    }
}

#include "ksymtab.h"
EXPORT_SYMBOL(pulse_deliver);
